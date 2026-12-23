#include "UI/Library/FUIDrawings.h"

/** How many straight pieces a curve and a circle have */
static constexpr int32 CurvePieces = 10;
static constexpr int32 CirclePieces = 28;

TResult<TArray<TArray<FVector2>>> FUIDrawings::Read(FStringView Drawing)
{
    TArray<TArray<FVector2>> Lines;
    const TArray<FString> Words = FString(Drawing).Split(" ", true);
    int32 Next = 0;
    const auto ReadPlaces = [&Words, &Next](TArrayView<float> Out)
    {
        for (float& Number : Out)
        {
            const TOptional<float> Value = Next < Words.Num() ? Words[Next].ToFloat() : TOptional<float>();
            if (!Value.IsSet())
            {
                return false;
            }
            Number = *Value;
            ++Next;
        }
        return true;
    };
    while (Next < Words.Num())
    {
        const FString Step = Words[Next++];
        float Numbers[6] = {};
        const int32 Count = Step == "M" || Step == "L" ? 2 : (Step == "C" ? 6 : (Step == "O" ? 3 : 0));
        if ((Count == 0 && Step != "Z") || !ReadPlaces(TArrayView<float>(Numbers, Count)))
        {
            return MakeError("The drawing '{}' goes wrong at '{}'.", Drawing, Step);
        }
        const FVector2 Place(Numbers[0], Numbers[1]);
        if (Step == "M")
        {
            Lines.Emplace().Add(Place);
            continue;
        }
        if (Step == "O")
        {
            TArray<FVector2>& Circle = Lines.Emplace();
            for (int32 Piece = 0; Piece <= CirclePieces; ++Piece)
            {
                const float Angle = 2.0f * FMath::Pi * static_cast<float>(Piece) / static_cast<float>(CirclePieces);
                Circle.Add(Place + FVector2(FMath::Cos(Angle), FMath::Sin(Angle)) * Numbers[2]);
            }
            continue;
        }
        if (Lines.IsEmpty())
        {
            return MakeError("The drawing '{}' has to begin with M or O.", Drawing);
        }
        TArray<FVector2>& Line = Lines.Last();
        if (Step == "L")
        {
            Line.Add(Place);
        }
        else if (Step == "Z")
        {
            const FVector2 First = Line[0];
            Line.Add(First);
        }
        else
        {
            const FVector2 Start = Line.Last();
            const FVector2 Second(Numbers[2], Numbers[3]);
            const FVector2 End(Numbers[4], Numbers[5]);
            for (int32 Piece = 1; Piece <= CurvePieces; ++Piece)
            {
                const float Along = static_cast<float>(Piece) / static_cast<float>(CurvePieces);
                const float Left = 1.0f - Along;
                Line.Add(Start * (Left * Left * Left) + Place * (3.0f * Left * Left * Along)
                    + Second * (3.0f * Left * Along * Along) + End * (Along * Along * Along));
            }
        }
    }
    return Lines;
}
