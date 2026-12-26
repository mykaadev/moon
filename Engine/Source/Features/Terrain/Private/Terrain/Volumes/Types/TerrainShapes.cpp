#include "Terrain/Volumes/Types/TerrainShapes.h"

/** How far beyond its own reach a tunnel looks for the pieces of its spline that are near */
static constexpr float FarPiece = 1000.0f;

/** How many straight pieces the bow of an arch has, and how many corners the outline of a round shape */
static constexpr int32 ArchPieces = 24;
static constexpr int32 OutlineCorners = 48;

/** How much thicker the feet of an arch are than its top */
static constexpr float FootShare = 0.6f;

/** The sizes of the axes of Space, never 0 */
static FVector GetScale(const FTransform& Space)
{
    return FVector::Max(Space.Scale.GetAbs(), FVector::One() * 1.0e-3f);
}

/** Point seen from the middle of Space along its axes, in centimeters */
static FVector ToLocal(const FTransform& Space, const FVector& Point)
{
    return Space.Rotation.Inverse().RotateVector(Point - Space.Location);
}

/** Sets the box around a box of Half along the axes of Space */
static void SetBox(const FTransform& Space, const FVector& Half, FVector& OutMin, FVector& OutMax)
{
    const FVector X = Space.Rotation.RotateVector(FVector(Half.X, 0.0f, 0.0f)).GetAbs();
    const FVector Y = Space.Rotation.RotateVector(FVector(0.0f, Half.Y, 0.0f)).GetAbs();
    const FVector Z = Space.Rotation.RotateVector(FVector(0.0f, 0.0f, Half.Z)).GetAbs();
    OutMin = Space.Location - X - Y - Z;
    OutMax = Space.Location + X + Y + Z;
}

/** The distance to the outside of a rectangle, where Away is how far each side was passed, below 0 inside */
static float JoinSides(float First, float Second)
{
    const float Outside = FVector2(LMathLibrary::Max(First, 0.0f), LMathLibrary::Max(Second, 0.0f)).Length();
    return Outside + LMathLibrary::Min(LMathLibrary::Max(First, Second), 0.0f);
}

bool FTerrainShape::GetBounds(const FTerrainAreaSource&, FVector&, FVector&) const
{
    return false;
}

void FTerrainShape::Measure(const FTerrainAreaSource&, TArrayView<const FVector>, TArrayView<float> OutDistances) const
{
    for (float& Distance : OutDistances)
    {
        Distance = LMathLibrary::MaxFloat;
    }
}

TArray<TArray<FVector>> FTerrainShape::GetOutlines(const FTerrainAreaSource&) const
{
    return {};
}

bool FTerrainTunnelShape::GetBounds(const FTerrainAreaSource& Source, FVector& OutMin, FVector& OutMax) const
{
    if (Source.Spline.IsEmpty())
    {
        return false;
    }
    Source.Spline.GetBounds(OutMin, OutMax);
    const float More = LMathLibrary::Max(Height, 0.0f) + LMathLibrary::Max(Beyond, 0.0f);
    OutMin -= FVector(More, More, More);
    OutMax += FVector(More, More, More);
    return true;
}

void FTerrainTunnelShape::Measure(
    const FTerrainAreaSource& Source, TArrayView<const FVector> Points, TArrayView<float> OutDistances) const
{
    if (Points.IsEmpty())
    {
        return;
    }
    FVector Min = Points[0];
    FVector Max = Points[0];
    for (const FVector& Point : Points)
    {
        Min = FVector::Min(Min, Point);
        Max = FVector::Max(Max, Point);
    }
    const TArray<int32> Pieces = Source.Spline.GatherPieces(
        FVector2(Min.X, Min.Y), FVector2(Max.X, Max.Y), LMathLibrary::Max(Height, 0.0f) + LMathLibrary::Max(Beyond, 0.0f) + FarPiece);
    const float High = LMathLibrary::Max(Height, 1.0f);
    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        const FSplinePlace Place = Pieces.IsEmpty() ? Source.Spline.FindNearest(Points[Index])
                                                    : Source.Spline.FindNearest(Points[Index], Pieces);

        // Across the tunnel, up from its floor, and beyond its ends
        const FVector Away = Points[Index] - Place.Location;
        const FVector Side = FVector::CrossProduct(Place.Direction, FVector::Up()).GetSafeNormal();
        const FVector Across = Side.IsNearlyZero() ? FVector::Right() : Side;
        const FVector Up = FVector::CrossProduct(Across, Place.Direction).GetSafeNormal();
        const float Half = LMathLibrary::Max(Place.Width * 0.5f, 1.0f);
        const float Round = LMathLibrary::Clamp(Roundness, 0.0f, 1.0f) * LMathLibrary::Min(Half, High);
        const float Rise = FVector::DotProduct(Away, Up);

        // A rounded rectangle that reaches below the floor, so only its upper corners are round, cut off at the floor
        const float Sideways = LMathLibrary::Abs(FVector::DotProduct(Away, Across)) - Half + Round;
        const float Upward = LMathLibrary::Abs(Rise - (High - Round) * 0.5f) - (High + Round) * 0.5f + Round;
        const float Profile = LMathLibrary::Max(JoinSides(Sideways, Upward) - Round, -Rise);
        const float Along = LMathLibrary::Abs(FVector::DotProduct(Away, Place.Direction)) - LMathLibrary::Max(Beyond, 1.0f);
        OutDistances[Index] = JoinSides(Profile, Along);
    }
}

TArray<TArray<FVector>> FTerrainTunnelShape::GetOutlines(const FTerrainAreaSource& Source) const
{
    TArray<TArray<FVector>> Lines;
    if (Source.Spline.IsEmpty())
    {
        return Lines;
    }

    // The two edges of the floor and the middle of the ceiling
    Lines.SetNum(3);
    for (const FSplinePlace& Place : Source.Spline.GetPlaces())
    {
        const FVector Side = FVector::CrossProduct(Place.Direction, FVector::Up()).GetSafeNormal();
        const FVector Across = Side.IsNearlyZero() ? FVector::Right() : Side;
        const FVector Up = FVector::CrossProduct(Across, Place.Direction).GetSafeNormal();
        Lines[0].Add(Place.Location + Across * (Place.Width * 0.5f));
        Lines[1].Add(Place.Location - Across * (Place.Width * 0.5f));
        Lines[2].Add(Place.Location + Up * Height);
    }
    return Lines;
}

bool FTerrainCaveShape::GetBounds(const FTerrainAreaSource& Source, FVector& OutMin, FVector& OutMax) const
{
    const FVector Half = Size * GetScale(Source.Space) * 0.5f;
    SetBox(Source.Space, Half, OutMin, OutMax);
    return Half.GetMin() > 0.0f;
}

void FTerrainCaveShape::Measure(
    const FTerrainAreaSource& Source, TArrayView<const FVector> Points, TArrayView<float> OutDistances) const
{
    const FVector Half = FVector::Max(Size * GetScale(Source.Space) * 0.5f, FVector::One());
    const FVector Shares(1.0f / Half.X, 1.0f / Half.Y, 1.0f / Half.Z);
    const float Lowest = -Half.Z * (1.0f - LMathLibrary::Clamp(Floor, 0.0f, 1.0f));
    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        // Close to right near the surface of a stretched ball, and right for a round one
        const FVector Local = ToLocal(Source.Space, Points[Index]);
        const float Share = (Local * Shares).Length();
        const float Slope = (Local * Shares * Shares).Length();
        const float Ball = Slope > LMathLibrary::SmallNumber && Share > 1.0e-3f ? Share * (Share - 1.0f) / Slope : -Half.GetMin();
        OutDistances[Index] = LMathLibrary::Max(Ball, Lowest - Local.Z);
    }
}

TArray<TArray<FVector>> FTerrainCaveShape::GetOutlines(const FTerrainAreaSource& Source) const
{
    const FVector Half = Size * GetScale(Source.Space) * 0.5f;
    TArray<TArray<FVector>> Lines;
    Lines.SetNum(3);
    for (int32 Corner = 0; Corner <= OutlineCorners; ++Corner)
    {
        const float Angle = 2.0f * LMathLibrary::Pi * static_cast<float>(Corner) / static_cast<float>(OutlineCorners);
        const float Cos = LMathLibrary::Cos(Angle);
        const float Sin = LMathLibrary::Sin(Angle);
        const FVector Rings[] = {FVector(Cos, Sin, 0.0f), FVector(Cos, 0.0f, Sin), FVector(0.0f, Cos, Sin)};
        for (int32 Ring = 0; Ring < 3; ++Ring)
        {
            Lines[Ring].Add(Source.Space.Location + Source.Space.Rotation.RotateVector(Rings[Ring] * Half));
        }
    }
    return Lines;
}

bool FTerrainBoxShape::GetBounds(const FTerrainAreaSource& Source, FVector& OutMin, FVector& OutMax) const
{
    const FVector Half = Size * GetScale(Source.Space) * 0.5f;
    SetBox(Source.Space, Half, OutMin, OutMax);
    return Half.GetMin() > 0.0f;
}

void FTerrainBoxShape::Measure(
    const FTerrainAreaSource& Source, TArrayView<const FVector> Points, TArrayView<float> OutDistances) const
{
    const FVector Half = Size * GetScale(Source.Space) * 0.5f;
    const float Round = LMathLibrary::Clamp(Rounding, 0.0f, Half.GetMin());
    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        const FVector Away = ToLocal(Source.Space, Points[Index]).GetAbs() - Half + FVector::One() * Round;
        OutDistances[Index] =
            FVector::Max(Away, FVector::Zero()).Length() + LMathLibrary::Min(Away.GetMax(), 0.0f) - Round;
    }
}

TArray<TArray<FVector>> FTerrainBoxShape::GetOutlines(const FTerrainAreaSource& Source) const
{
    const FVector Half = Size * GetScale(Source.Space) * 0.5f;
    const auto At = [&Source, &Half](float X, float Y, float Z)
    {
        return Source.Space.Location + Source.Space.Rotation.RotateVector(FVector(X, Y, Z) * Half);
    };
    TArray<TArray<FVector>> Lines;
    for (const float Z : {-1.0f, 1.0f})
    {
        Lines.Add({At(-1.0f, -1.0f, Z), At(1.0f, -1.0f, Z), At(1.0f, 1.0f, Z), At(-1.0f, 1.0f, Z), At(-1.0f, -1.0f, Z)});
    }
    for (const float X : {-1.0f, 1.0f})
    {
        for (const float Y : {-1.0f, 1.0f})
        {
            Lines.Add({At(X, Y, -1.0f), At(X, Y, 1.0f)});
        }
    }
    return Lines;
}

TArray<FVector> FTerrainArchShape::GetLine(const FTerrainAreaSource& Source) const
{
    const FVector Scale = GetScale(Source.Space);
    const float Half = Width * Scale.Y * 0.5f;
    const float High = Height * Scale.Z;
    const float Deep = Depth * Scale.Z;
    TArray<FVector> Line;
    Line.Reserve(ArchPieces + 3);
    const auto Add = [&Line, &Source](float Across, float Up)
    {
        Line.Add(Source.Space.Location + Source.Space.Rotation.RotateVector(FVector(0.0f, Across, Up)));
    };
    Add(Half, -Deep);
    for (int32 Piece = 0; Piece <= ArchPieces; ++Piece)
    {
        const float Angle = LMathLibrary::Pi * static_cast<float>(Piece) / static_cast<float>(ArchPieces);
        Add(LMathLibrary::Cos(Angle) * Half, LMathLibrary::Sin(Angle) * High);
    }
    Add(-Half, -Deep);
    return Line;
}

float FTerrainArchShape::GetRadius(const FTerrainAreaSource& Source, float Share) const
{
    const float Top = Thickness * GetScale(Source.Space).X * 0.5f;
    return Top * (1.0f + FootShare * (1.0f - LMathLibrary::Clamp(Share, 0.0f, 1.0f)));
}

bool FTerrainArchShape::GetBounds(const FTerrainAreaSource& Source, FVector& OutMin, FVector& OutMax) const
{
    const float Reach = GetRadius(Source, 0.0f);
    const TArray<FVector> Line = GetLine(Source);
    OutMin = Line[0];
    OutMax = Line[0];
    for (const FVector& Point : Line)
    {
        OutMin = FVector::Min(OutMin, Point);
        OutMax = FVector::Max(OutMax, Point);
    }
    OutMin -= FVector::One() * Reach;
    OutMax += FVector::One() * Reach;
    return Width > 0.0f && Height > 0.0f;
}

void FTerrainArchShape::Measure(
    const FTerrainAreaSource& Source, TArrayView<const FVector> Points, TArrayView<float> OutDistances) const
{
    const TArray<FVector> Line = GetLine(Source);
    const float High = LMathLibrary::Max(Height * GetScale(Source.Space).Z, 1.0f);
    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        float NearestSquared = LMathLibrary::MaxFloat;
        FVector Nearest;
        for (int32 Piece = 0; Piece + 1 < Line.Num(); ++Piece)
        {
            const FVector Way = Line[Piece + 1] - Line[Piece];
            const FVector ToPoint = Points[Index] - Line[Piece];
            const float Along = LMathLibrary::Clamp(
                FVector::DotProduct(ToPoint, Way) / LMathLibrary::Max(Way.LengthSquared(), LMathLibrary::SmallNumber), 0.0f, 1.0f);
            const FVector Place = Line[Piece] + Way * Along;
            const float Squared = (Points[Index] - Place).LengthSquared();
            if (Squared < NearestSquared)
            {
                NearestSquared = Squared;
                Nearest = Place;
            }
        }
        OutDistances[Index] =
            LMathLibrary::Sqrt(NearestSquared) - GetRadius(Source, ToLocal(Source.Space, Nearest).Z / High);
    }
}

TArray<TArray<FVector>> FTerrainArchShape::GetOutlines(const FTerrainAreaSource& Source) const
{
    return {GetLine(Source)};
}
