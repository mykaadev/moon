#include "Blockout/Types/BlockoutForms.h"

#include "Blockout/Libraries/LBlockoutSolidsLibrary.h"

/** The smallest thickness an arch leaves for its opening, as a share of its size */
static constexpr float SmallestOpening = 0.1f;

/** An outline seen from the side, in X and Z, pulled along Y to the width Width around the origin */
static FBlockoutSolid MakeSide(const TArray<FVector2>& Outline, float Width)
{
    // Lying down, X stays and the outline's height is Y; stood up again, Y becomes Z and the pull goes along -Y
    FBlockoutSolid Solid = LBlockoutSolidsLibrary::MakePrism(Outline, Width);
    for (FVector& Point : Solid.Points)
    {
        Point = FVector(Point.X, Width * 0.5f - Point.Z, Point.Y);
    }
    return Solid;
}

/** The corners of a round outline that fills Size, whose sides face along X and Y where there are four of them */
static TArray<FVector2> MakeRing(const FVector& Size, int32 Sides)
{
    // Four corners go into those of the box; more of them touch its sides
    const float Reach = Sides == 4 ? LMathLibrary::Sqrt(2.0f) : 1.0f;
    TArray<FVector2> Ring;
    for (int32 Side = 0; Side < Sides; ++Side)
    {
        const float Angle = 2.0f * LMathLibrary::Pi * (static_cast<float>(Side) + (Sides == 4 ? 0.5f : 0.0f)) / static_cast<float>(Sides);
        Ring.Add(FVector2(LMathLibrary::Cos(Angle) * Size.X * 0.5f * Reach, LMathLibrary::Sin(Angle) * Size.Y * 0.5f * Reach));
    }
    return Ring;
}

FBlockoutSolid FBlockoutForm::Make(const FVector&) const
{
    return FBlockoutSolid();
}

FBlockoutSolid FBlockoutBox::Make(const FVector& Size) const
{
    const float X = Size.X * 0.5f;
    const float Y = Size.Y * 0.5f;
    return LBlockoutSolidsLibrary::MakePrism(
        TArray<FVector2>{FVector2(-X, -Y), FVector2(X, -Y), FVector2(X, Y), FVector2(-X, Y)}, Size.Z);
}

FBlockoutSolid FBlockoutRamp::Make(const FVector& Size) const
{
    const float X = Size.X * 0.5f;
    return MakeSide({FVector2(-X, 0.0f), FVector2(X, 0.0f), FVector2(X, Size.Z)}, Size.Y);
}

FBlockoutSolid FBlockoutStairs::Make(const FVector& Size) const
{
    const int32 Steps = LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Ceil(Size.Z / LMathLibrary::Max(StepHeight, 1.0f) - 0.001f)), 1, 512);
    const float Run = Size.X / static_cast<float>(Steps);
    const float Rise = Size.Z / static_cast<float>(Steps);
    TArray<FVector2> Outline = {FVector2(-Size.X * 0.5f, 0.0f), FVector2(Size.X * 0.5f, 0.0f)};
    for (int32 Step = Steps; Step > 0; --Step)
    {
        const float Top = Rise * static_cast<float>(Step);
        Outline.Add(FVector2(Size.X * 0.5f - Run * static_cast<float>(Steps - Step), Top));
        Outline.Add(FVector2(Size.X * 0.5f - Run * static_cast<float>(Steps - Step + 1), Top));
    }
    return MakeSide(Outline, Size.Y);
}

FBlockoutSolid FBlockoutCylinder::Make(const FVector& Size) const
{
    return LBlockoutSolidsLibrary::MakePrism(MakeRing(Size, LMathLibrary::Max(Sides, 3)), Size.Z);
}

FBlockoutSolid FBlockoutCone::Make(const FVector& Size) const
{
    FBlockoutSolid Solid;
    TArray<int32> Bottom;
    for (const FVector2 Corner : MakeRing(Size, LMathLibrary::Max(Sides, 3)))
    {
        Bottom.Insert(Solid.Points.Num(), 0);
        Solid.Points.Add(FVector(Corner.X, Corner.Y, 0.0f));
    }
    const int32 Count = Solid.Points.Num();
    Solid.Points.Add(FVector(0.0f, 0.0f, Size.Z));
    Solid.Faces.Add(FBlockoutFace(Bottom));
    for (int32 Side = 0; Side < Count; ++Side)
    {
        Solid.Faces.Add(FBlockoutFace({Side, (Side + 1) % Count, Count}));
    }
    return Solid;
}

FBlockoutSolid FBlockoutArch::Make(const FVector& Size) const
{
    // The opening ends in half of a circle, squeezed when the wall is low
    const float Outer = Size.X * 0.5f;
    const float Inner = LMathLibrary::Max(Outer - Thickness, Outer * SmallestOpening);
    const float Top = LMathLibrary::Max(Size.Z - Thickness, Size.Z * SmallestOpening);
    const float Round = LMathLibrary::Min(Inner, Top);
    TArray<FVector2> Outline = {FVector2(-Outer, 0.0f), FVector2(-Inner, 0.0f)};
    const int32 Count = LMathLibrary::Max(Pieces, 2);
    for (int32 Piece = Top > Round ? 0 : 1; Piece <= (Top > Round ? Count : Count - 1); ++Piece)
    {
        const float Angle = LMathLibrary::Pi * static_cast<float>(Piece) / static_cast<float>(Count);
        Outline.Add(FVector2(-Inner * LMathLibrary::Cos(Angle), Top - Round + Round * LMathLibrary::Sin(Angle)));
    }
    Outline.Append({FVector2(Inner, 0.0f), FVector2(Outer, 0.0f), FVector2(Outer, Size.Z), FVector2(-Outer, Size.Z)});
    return MakeSide(Outline, Size.Y);
}
