#include "Terrain/Modifiers/Types/TerrainAreas.h"

/** The steepest that the plane of a tilted entity gets, as the least height of its normal */
static constexpr float LeastUp = 0.1f;

/** How many corners the outline of a circle has */
static constexpr int32 CircleCorners = 64;

// The entity of an area seen from above: its middle, its axes with their lengths, and its plane
struct FFlatSpace final
{
    /** The flat space of Space */
    explicit FFlatSpace(const FTransform& Space)
        : Middle(Space.Location)
        , Scale(LMathLibrary::Abs(Space.Scale.X), LMathLibrary::Abs(Space.Scale.Y))
        , Normal(Space.Rotation.RotateVector(FVector::Up()))
    {
        const FVector Ahead = Space.Rotation.RotateVector(FVector::Forward());
        const FVector2 Flat(Ahead.X, Ahead.Y);
        const float Length = Flat.Length();
        Forward = Length > LMathLibrary::SmallNumber ? Flat / Length : FVector2(1.0f, 0.0f);
        Normal = Normal.Z < 0.0f ? Normal * -1.0f : Normal;
        Normal.Z = LMathLibrary::Max(Normal.Z, LeastUp);
    }

    /** Point from the middle along the entity's own X and Y, in centimeters */
    [[nodiscard]] FVector2 ToLocal(const FVector& Point) const
    {
        const FVector2 Away(Point.X - Middle.X, Point.Y - Middle.Y);
        return FVector2(FVector2::DotProduct(Away, Forward), Away.Y * Forward.X - Away.X * Forward.Y);
    }

    /** The point Local along the entity's own X and Y */
    [[nodiscard]] FVector2 FromLocal(FVector2 Local) const
    {
        return FVector2(Middle.X + Forward.X * Local.X - Forward.Y * Local.Y,
            Middle.Y + Forward.Y * Local.X + Forward.X * Local.Y);
    }

    /** The height of the entity's plane at Point */
    [[nodiscard]] float GetHeight(const FVector& Point) const
    {
        return Middle.Z - ((Point.X - Middle.X) * Normal.X + (Point.Y - Middle.Y) * Normal.Y) / Normal.Z;
    }

    /** The middle, the lengths of the axes, the way of the X axis, and the way the plane faces */
    FVector Middle;
    FVector2 Scale;
    FVector2 Forward;
    FVector Normal;
};

/** The places of Path seen from above */
static TArray<FVector2> GetFlatLine(const MSplinePath& Path)
{
    TArray<FVector2> Line;
    for (const FSplinePlace& Place : Path.GetPlaces())
    {
        Line.Add(FVector2(Place.Location.X, Place.Location.Y));
    }
    return Line;
}

bool FTerrainArea::GetBounds(const FTerrainAreaSource&, FVector2&, FVector2&) const
{
    return false;
}

void FTerrainArea::Measure(const FTerrainAreaSource&, FTerrainPatch&) const
{
}

TArray<TArray<FVector2>> FTerrainArea::GetOutlines(const FTerrainAreaSource&) const
{
    return {};
}

bool FTerrainCircleArea::GetBounds(const FTerrainAreaSource& Source, FVector2& OutMin, FVector2& OutMax) const
{
    const FFlatSpace Flat(Source.Space);
    const float Widest = Radius * LMathLibrary::Max(Flat.Scale.X, Flat.Scale.Y);
    OutMin = FVector2(Flat.Middle.X - Widest, Flat.Middle.Y - Widest);
    OutMax = FVector2(Flat.Middle.X + Widest, Flat.Middle.Y + Widest);
    return Widest > 0.0f;
}

void FTerrainCircleArea::Measure(const FTerrainAreaSource& Source, FTerrainPatch& Patch) const
{
    const FFlatSpace Flat(Source.Space);
    const FVector2 Reach(LMathLibrary::Max(Radius * Flat.Scale.X, 0.01f), LMathLibrary::Max(Radius * Flat.Scale.Y, 0.01f));
    const float Mean = (Reach.X + Reach.Y) * 0.5f;
    for (int32 Index = 0; Index < Patch.Num(); ++Index)
    {
        // A stretched circle measures its distance as if it were round, which is right for one that is
        const FVector2 Local = Flat.ToLocal(Patch.Points[Index]);
        const FVector2 Share(Local.X / Reach.X, Local.Y / Reach.Y);
        Patch.Distances[Index] = (Share.Length() - 1.0f) * Mean;
        Patch.Heights[Index] = Flat.GetHeight(Patch.Points[Index]);
        Patch.Places[Index] = FVector2(Share.Y * 0.5f + 0.5f, 0.5f - Share.X * 0.5f);
    }
}

TArray<TArray<FVector2>> FTerrainCircleArea::GetOutlines(const FTerrainAreaSource& Source) const
{
    const FFlatSpace Flat(Source.Space);
    TArray<FVector2> Circle;
    for (int32 Corner = 0; Corner <= CircleCorners; ++Corner)
    {
        const float Angle = 2.0f * LMathLibrary::Pi * static_cast<float>(Corner) / static_cast<float>(CircleCorners);
        Circle.Add(Flat.FromLocal(
            FVector2(LMathLibrary::Cos(Angle) * Radius * Flat.Scale.X, LMathLibrary::Sin(Angle) * Radius * Flat.Scale.Y)));
    }
    return {Circle};
}

bool FTerrainBoxArea::GetBounds(const FTerrainAreaSource& Source, FVector2& OutMin, FVector2& OutMax) const
{
    const FFlatSpace Flat(Source.Space);
    const FVector2 Half(Size.X * Flat.Scale.X * 0.5f, Size.Y * Flat.Scale.Y * 0.5f);
    const FVector2 Reach(LMathLibrary::Abs(Flat.Forward.X) * Half.X + LMathLibrary::Abs(Flat.Forward.Y) * Half.Y,
        LMathLibrary::Abs(Flat.Forward.Y) * Half.X + LMathLibrary::Abs(Flat.Forward.X) * Half.Y);
    OutMin = FVector2(Flat.Middle.X, Flat.Middle.Y) - Reach;
    OutMax = FVector2(Flat.Middle.X, Flat.Middle.Y) + Reach;
    return Half.X > 0.0f && Half.Y > 0.0f;
}

void FTerrainBoxArea::Measure(const FTerrainAreaSource& Source, FTerrainPatch& Patch) const
{
    const FFlatSpace Flat(Source.Space);
    const FVector2 Half(
        LMathLibrary::Max(Size.X * Flat.Scale.X * 0.5f, 0.01f), LMathLibrary::Max(Size.Y * Flat.Scale.Y * 0.5f, 0.01f));
    for (int32 Index = 0; Index < Patch.Num(); ++Index)
    {
        const FVector2 Local = Flat.ToLocal(Patch.Points[Index]);
        const FVector2 Beyond(LMathLibrary::Abs(Local.X) - Half.X, LMathLibrary::Abs(Local.Y) - Half.Y);
        const FVector2 Outside(LMathLibrary::Max(Beyond.X, 0.0f), LMathLibrary::Max(Beyond.Y, 0.0f));
        Patch.Distances[Index] = Outside.Length() + LMathLibrary::Min(LMathLibrary::Max(Beyond.X, Beyond.Y), 0.0f);
        Patch.Heights[Index] = Flat.GetHeight(Patch.Points[Index]);
        Patch.Places[Index] = FVector2(Local.Y / Half.Y * 0.5f + 0.5f, 0.5f - Local.X / Half.X * 0.5f);
    }
}

TArray<TArray<FVector2>> FTerrainBoxArea::GetOutlines(const FTerrainAreaSource& Source) const
{
    const FFlatSpace Flat(Source.Space);
    const FVector2 Half(Size.X * Flat.Scale.X * 0.5f, Size.Y * Flat.Scale.Y * 0.5f);
    TArray<FVector2> Box;
    for (const FVector2 Corner : {FVector2(1.0f, 1.0f), FVector2(1.0f, -1.0f), FVector2(-1.0f, -1.0f),
             FVector2(-1.0f, 1.0f), FVector2(1.0f, 1.0f)})
    {
        Box.Add(Flat.FromLocal(FVector2(Corner.X * Half.X, Corner.Y * Half.Y)));
    }
    return {Box};
}

bool FTerrainSplineArea::GetBounds(const FTerrainAreaSource& Source, FVector2& OutMin, FVector2& OutMax) const
{
    if (Source.Spline.IsEmpty())
    {
        return false;
    }
    FVector Min;
    FVector Max;
    Source.Spline.GetBounds(Min, Max);
    const float More = LMathLibrary::Max(Extra, 0.0f);
    OutMin = FVector2(Min.X - More, Min.Y - More);
    OutMax = FVector2(Max.X + More, Max.Y + More);
    return true;
}

void FTerrainSplineArea::Measure(const FTerrainAreaSource& Source, FTerrainPatch& Patch) const
{
    // Far pieces cannot be the nearest of any sample here, unless there are no near ones
    FVector2 Min(Patch.Points[0].X, Patch.Points[0].Y);
    FVector2 Max = Min;
    for (const FVector& Point : Patch.Points)
    {
        Min = FVector2(LMathLibrary::Min(Min.X, Point.X), LMathLibrary::Min(Min.Y, Point.Y));
        Max = FVector2(LMathLibrary::Max(Max.X, Point.X), LMathLibrary::Max(Max.Y, Point.Y));
    }
    const FVector2 Middle = (Min + Max) * 0.5f;
    const FSplinePlace Near = Source.Spline.FindNearestFlat(Middle);
    const float Farthest = FVector2::Distance(Middle, FVector2(Near.Location.X, Near.Location.Y)) + (Max - Min).Length();
    const TArray<int32> Pieces = Source.Spline.GatherPieces(Min, Max, Farthest);
    const float Length = LMathLibrary::Max(Source.Spline.GetLength(), 0.01f);
    for (int32 Index = 0; Index < Patch.Num(); ++Index)
    {
        const FVector2 Point(Patch.Points[Index].X, Patch.Points[Index].Y);
        const FSplinePlace Place = Source.Spline.FindNearestFlat(Point, Pieces);
        const FVector2 Away = Point - FVector2(Place.Location.X, Place.Location.Y);
        const float Half = LMathLibrary::Max(Place.Width * 0.5f + Extra, 0.0f);
        const float Side = Away.Y * Place.Direction.X - Away.X * Place.Direction.Y;
        Patch.Distances[Index] = Away.Length() - Half;
        Patch.Heights[Index] = Place.Location.Z;
        Patch.Places[Index] =
            FVector2(LMathLibrary::Clamp(Side / LMathLibrary::Max(Half, 0.01f), -1.0f, 1.0f) * 0.5f + 0.5f, Place.Along / Length);
    }
}

TArray<TArray<FVector2>> FTerrainSplineArea::GetOutlines(const FTerrainAreaSource& Source) const
{
    TArray<TArray<FVector2>> Lines;
    for (const float Side : {-1.0f, 1.0f})
    {
        TArray<FVector2>& Line = Lines.Emplace();
        for (const FSplinePlace& Place : Source.Spline.GetPlaces())
        {
            const FVector2 Right = FVector2(-Place.Direction.Y, Place.Direction.X).GetSafeNormal();
            Line.Add(FVector2(Place.Location.X, Place.Location.Y)
                + Right * (Side * LMathLibrary::Max(Place.Width * 0.5f + Extra, 0.0f)));
        }
    }
    return Lines;
}

bool FTerrainInsideArea::GetBounds(const FTerrainAreaSource& Source, FVector2& OutMin, FVector2& OutMax) const
{
    if (Source.Spline.IsEmpty())
    {
        return false;
    }
    FVector Min;
    FVector Max;
    Source.Spline.GetBounds(Min, Max);
    OutMin = FVector2(Min.X, Min.Y);
    OutMax = FVector2(Max.X, Max.Y);
    return true;
}

void FTerrainInsideArea::Measure(const FTerrainAreaSource& Source, FTerrainPatch& Patch) const
{
    // Inside is where a line to the side crosses the border an odd number of times
    const TArray<FVector2> Line = GetFlatLine(Source.Spline);
    FVector2 Min;
    FVector2 Max;
    (void)GetBounds(Source, Min, Max);
    const FVector2 Size(LMathLibrary::Max(Max.X - Min.X, 0.01f), LMathLibrary::Max(Max.Y - Min.Y, 0.01f));
    for (int32 Index = 0; Index < Patch.Num(); ++Index)
    {
        const FVector2 Point(Patch.Points[Index].X, Patch.Points[Index].Y);
        bool bInside = false;
        float Nearest = LMathLibrary::MaxFloat;
        float Height = 0.0f;
        for (int32 Corner = 0; Corner < Line.Num(); ++Corner)
        {
            const int32 Next = (Corner + 1) % Line.Num();
            const FVector2 A = Line[Corner];
            const FVector2 B = Line[Next];
            if ((A.Y > Point.Y) != (B.Y > Point.Y) && Point.X < (B.X - A.X) * (Point.Y - A.Y) / (B.Y - A.Y) + A.X)
            {
                bInside = !bInside;
            }
            const FVector2 Along = B - A;
            const float Squared = Along.LengthSquared();
            const float Share =
                Squared > 0.0f ? LMathLibrary::Clamp(FVector2::DotProduct(Point - A, Along) / Squared, 0.0f, 1.0f) : 0.0f;
            const float Away = (A + Along * Share - Point).LengthSquared();
            if (Away < Nearest)
            {
                Nearest = Away;
                Height = LMathLibrary::Lerp(Source.Spline.GetPlaces()[Corner].Location.Z,
                    Source.Spline.GetPlaces()[Next].Location.Z, Share);
            }
        }
        Patch.Distances[Index] = LMathLibrary::Sqrt(Nearest) * (bInside ? -1.0f : 1.0f);
        Patch.Heights[Index] = Height;
        Patch.Places[Index] = FVector2((Point.Y - Min.Y) / Size.Y, 1.0f - (Point.X - Min.X) / Size.X);
    }
}

TArray<TArray<FVector2>> FTerrainInsideArea::GetOutlines(const FTerrainAreaSource& Source) const
{
    TArray<FVector2> Line = GetFlatLine(Source.Spline);
    if (!Line.IsEmpty())
    {
        Line.Add(FVector2(Line[0]));
    }
    return {Line};
}

bool FTerrainWholeArea::GetBounds(const FTerrainAreaSource&, FVector2& OutMin, FVector2& OutMax) const
{
    static constexpr float Farthest = 1.0e9f;
    OutMin = FVector2(-Farthest, -Farthest);
    OutMax = FVector2(Farthest, Farthest);
    return true;
}

void FTerrainWholeArea::Measure(const FTerrainAreaSource& Source, FTerrainPatch& Patch) const
{
    // Far from any edge, and one square of the entity's scale in meters for images
    static constexpr float Deep = -1.0e6f;
    const FFlatSpace Flat(Source.Space);
    for (int32 Index = 0; Index < Patch.Num(); ++Index)
    {
        const FVector2 Local = Flat.ToLocal(Patch.Points[Index]);
        Patch.Distances[Index] = Deep;
        Patch.Heights[Index] = Flat.GetHeight(Patch.Points[Index]);
        Patch.Places[Index] = FVector2(Local.Y / LMathLibrary::Max(Flat.Scale.Y * 100.0f, 0.01f) + 0.5f,
            0.5f - Local.X / LMathLibrary::Max(Flat.Scale.X * 100.0f, 0.01f));
    }
}
