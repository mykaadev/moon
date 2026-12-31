#include "Rendering/Types/FShaderStructs.h"

#include "Core/Misc/Libraries/LHashLibrary.h"

/** Where the instructions of SPIR-V start, and those that matter here. All of them are before the first type */
static constexpr int32 FirstInstruction = 5;
static constexpr uint32 NameInstruction = 5;
static constexpr uint32 FieldNameInstruction = 6;
static constexpr uint32 FieldPlaceInstruction = 72;
static constexpr uint32 PlaceDecoration = 35;
static constexpr uint32 FirstType = 19;
static constexpr uint32 LastType = 39;

/** The text in Words, which ends with a zero */
static FString ReadText(TArrayView<const uint32> Words)
{
    const char* const Text = reinterpret_cast<const char*>(Words.GetData());
    int32 Length = 0;
    while (Length < Words.Num() * 4 && Text[Length] != 0)
    {
        ++Length;
    }
    return FString(FStringView(Text, Length));
}

/** A hash of Words, continuing Seed */
static uint64 HashWords(uint64 Seed, TArrayView<const uint32> Words)
{
    return LHashLibrary::Bytes(Seed, TArrayView<const uint8>(reinterpret_cast<const uint8*>(Words.GetData()), Words.Num() * 4));
}

FShaderStructs::FShaderStructs(TArrayView<const uint32> Spirv)
{
    for (int32 At = FirstInstruction; At < Spirv.Num();)
    {
        const uint32 Kind = Spirv[At] & 0xFFFF;
        const int32 Length = static_cast<int32>(Spirv[At] >> 16);
        if (Length == 0 || At + Length > Spirv.Num() || (Kind >= FirstType && Kind <= LastType))
        {
            break;
        }

        // The words of each are its id, the number of the field, and what is said of it. Sums, as the fields come in any order
        const TArrayView<const uint32> Words = Spirv.Slice(At + 1, Length - 1);
        if (Kind == NameInstruction && Length > 2)
        {
            Structs.FindOrAdd(Words[0]).Name = ReadText(Words.Slice(1, Words.Num() - 1));
        }
        else if (Kind == FieldNameInstruction && Length > 3)
        {
            Structs.FindOrAdd(Words[0]).Fields += HashWords(Kind, Words.Slice(1, Words.Num() - 1));
        }
        else if (Kind == FieldPlaceInstruction && Length > 4 && Words[2] == PlaceDecoration)
        {
            FStruct& Struct = Structs.FindOrAdd(Words[0]);
            Struct.Fields += HashWords(Kind, Words.Slice(1, Words.Num() - 1));
            Struct.bPlaced = true;
        }
        At += Length;
    }
}

TResult<void> FShaderStructs::Match(const FShaderStructs& Built) const
{
    for (const auto& [Id, Struct] : Structs)
    {
        if (!Struct.bPlaced || Struct.Name.IsEmpty())
        {
            continue;
        }
        bool bKnown = false;
        bool bSame = false;
        for (const auto& [OtherId, Other] : Built.Structs)
        {
            if (Other.bPlaced && Other.Name == Struct.Name)
            {
                bKnown = true;
                bSame = bSame || Other.Fields == Struct.Fields;
            }
        }
        if (bKnown && !bSame)
        {
            return MakeError("the struct {} changed after this program was built. Build the program again.", Struct.Name);
        }
    }
    return {};
}
