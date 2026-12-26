#include "Animation/Poses/Libraries/LBlendSharesLibrary.h"

TArray<float> LBlendSharesLibrary::Get(TArrayView<const FVector2> Points, FVector2 At)
{
    TArray<float> Shares;
    if (Points.IsEmpty())
    {
        return Shares;
    }

    // Both ways count the same, though one can go to 400 cm/s and the other to 1
    FVector2 Low = Points[0];
    FVector2 High = Points[0];
    for (const FVector2& Point : Points)
    {
        Low = FVector2(LMathLibrary::Min(Low.X, Point.X), LMathLibrary::Min(Low.Y, Point.Y));
        High = FVector2(LMathLibrary::Max(High.X, Point.X), LMathLibrary::Max(High.Y, Point.Y));
    }
    const FVector2 Scale = FVector2(High.X > Low.X ? 1.0f / (High.X - Low.X) : 0.0f, High.Y > Low.Y ? 1.0f / (High.Y - Low.Y) : 0.0f);
    const auto GetWay = [Scale](FVector2 From, FVector2 To) { return FVector2((To.X - From.X) * Scale.X, (To.Y - From.Y) * Scale.Y); };

    // A point counts less the nearer the place is to any other one, and not at all from there on
    float All = 0.0f;
    for (const FVector2& Point : Points)
    {
        const FVector2 ToPlace = GetWay(Point, At);
        float Share = 1.0f;
        for (const FVector2& Other : Points)
        {
            const FVector2 ToOther = GetWay(Point, Other);
            const float Square = ToOther.X * ToOther.X + ToOther.Y * ToOther.Y;
            if (Square > 0.0f)
            {
                Share = LMathLibrary::Min(Share, 1.0f - (ToPlace.X * ToOther.X + ToPlace.Y * ToOther.Y) / Square);
            }
        }
        Shares.Add(LMathLibrary::Max(Share, 0.0f));
        All += Shares.Last();
    }
    for (float& Share : Shares)
    {
        Share /= All;
    }
    return Shares;
}
