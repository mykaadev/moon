#include "Core/Packing/Libraries/LCompressionLibrary.h"

#include "Core/Misc/Libraries/LMemoryLibrary.h"

// The shortest run that is worth to name by where it was before, and the bytes at the end that the format wants as they are
static constexpr int32 ShortestRun = 4;
static constexpr int32 LastLiterals = 5;
static constexpr int32 LastRunStart = 12;

// How many places that start alike are tried for each byte
static constexpr int32 MostTries = 48;

// How many bits the number of a group of places that start alike has
static constexpr int32 GroupBits = 14;

static uint32 ReadFour(const uint8* At)
{
    uint32 Value = 0;
    LMemoryLibrary::Copy(&Value, At, sizeof(Value));
    return Value;
}

void LCompressionLibrary::AddCount(TArray<uint8>& Out, int32 Count)
{
    static constexpr int32 InHead = 15;
    if (Count < InHead)
    {
        return;
    }
    Count -= InHead;
    for (; Count >= 255; Count -= 255)
    {
        Out.Add(255);
    }
    Out.Add(static_cast<uint8>(Count));
}

void LCompressionLibrary::AddRun(TArray<uint8>& Out, TArrayView<const uint8> Literals, int32 Offset, int32 Length)
{
    const int32 Left = Length > 0 ? Length - ShortestRun : 0;
    Out.Add(static_cast<uint8>((LMathLibrary::Min(Literals.Num(), 15) << 4) | LMathLibrary::Min(Left, 15)));
    AddCount(Out, Literals.Num());
    Out.Append(Literals.GetData(), Literals.Num());
    if (Length > 0)
    {
        Out.Add(static_cast<uint8>(Offset & 0xFF));
        Out.Add(static_cast<uint8>(Offset >> 8));
        AddCount(Out, Left);
    }
}

TArray<uint8> LCompressionLibrary::Compress(TArrayView<const uint8> Bytes)
{
    ENGINE_CHECKF(Bytes.Num() <= MostBytes, "At most {} bytes are compressed at once.", MostBytes);
    TArray<uint8> Out;
    Out.Reserve(Bytes.Num() / 2 + 16);
    const uint8* const From = Bytes.GetData();
    const int32 Count = Bytes.Num();

    // By group, the last place that starts so; and by place, the one before it of its group
    TArray<int32> Last;
    Last.SetNum(1 << GroupBits, IndexNone);
    TArray<int32> Earlier;
    Earlier.SetNum(Count, IndexNone);
    const auto Remember = [&](int32 Place)
    {
        const uint32 Group = (ReadFour(From + Place) * 2654435761u) >> (32 - GroupBits);
        Earlier[Place] = Last[static_cast<int32>(Group)];
        Last[static_cast<int32>(Group)] = Place;
    };
    int32 Written = 0;
    int32 At = 0;
    while (At + LastRunStart <= Count)
    {
        Remember(At);
        int32 Best = 0;
        int32 BestPlace = 0;
        int32 Tries = 0;
        for (int32 Place = Earlier[At]; Place != IndexNone && At - Place <= 65535 && Tries < MostTries; Place = Earlier[Place], ++Tries)
        {
            if (ReadFour(From + Place) != ReadFour(From + At) || (At + Best < Count - LastLiterals && From[Place + Best] != From[At + Best]))
            {
                continue;
            }
            int32 Length = ShortestRun;
            while (At + Length < Count - LastLiterals && From[Place + Length] == From[At + Length])
            {
                ++Length;
            }
            if (Length > Best)
            {
                Best = Length;
                BestPlace = Place;
            }
        }
        if (Best < ShortestRun)
        {
            ++At;
            continue;
        }
        AddRun(Out, Bytes.Slice(Written, At - Written), At - BestPlace, Best);
        const int32 End = At + Best;
        for (++At; At < End; ++At)
        {
            if (At + LastRunStart <= Count)
            {
                Remember(At);
            }
        }
        Written = End;
    }
    AddRun(Out, Bytes.Slice(Written, Count - Written), 0, 0);
    return Out;
}

bool LCompressionLibrary::ReadCount(TArrayView<const uint8> Bytes, int32& At, int32& Count)
{
    if (Count < 15)
    {
        return true;
    }
    uint8 More = 255;
    while (More == 255)
    {
        if (At >= Bytes.Num() || Count > MostBytes)
        {
            return false;
        }
        More = Bytes[At++];
        Count += More;
    }
    return true;
}

bool LCompressionLibrary::Decompress(TArrayView<const uint8> Bytes, TArrayView<uint8> Out)
{
    int32 At = 0;
    int32 Written = 0;
    while (At < Bytes.Num())
    {
        const uint8 Head = Bytes[At++];
        int32 Literals = Head >> 4;
        if (!ReadCount(Bytes, At, Literals) || Literals > Bytes.Num() - At || Literals > Out.Num() - Written)
        {
            return false;
        }
        LMemoryLibrary::Copy(Out.GetData() + Written, Bytes.GetData() + At, static_cast<size_t>(Literals));
        At += Literals;
        Written += Literals;
        if (At == Bytes.Num())
        {
            break;
        }
        if (Bytes.Num() - At < 2)
        {
            return false;
        }
        const int32 Offset = Bytes[At] | (Bytes[At + 1] << 8);
        At += 2;
        int32 Length = Head & 15;
        if (!ReadCount(Bytes, At, Length))
        {
            return false;
        }
        Length += ShortestRun;
        if (Offset == 0 || Offset > Written || Length > Out.Num() - Written)
        {
            return false;
        }

        // A run can reach into itself, as for one byte many times
        uint8* const To = Out.GetData() + Written;
        const uint8* const Before = To - Offset;
        if (Offset >= Length)
        {
            LMemoryLibrary::Copy(To, Before, static_cast<size_t>(Length));
        }
        else
        {
            for (int32 Index = 0; Index < Length; ++Index)
            {
                To[Index] = Before[Index];
            }
        }
        Written += Length;
    }
    return Written == Out.Num();
}
