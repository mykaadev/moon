#include "Water/Types/WaterBodies.h"

#include "Core/Math/Libraries/LPolygonsLibrary.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Water/Libraries/LWaterMeshesLibrary.h"

/** Texture coordinates are in meters */
static constexpr float PerMeter = 0.01f;

/** The pull of the Earth, in centimeters per second squared */
static constexpr float Gravity = 981.0f;

/** How many squares a flat rectangle has along a side */
static constexpr int32 RectangleSquares = 16;

/** How long a piece of a river is, how far its places are apart, and how many corners it has across */
static constexpr float RiverPiece = 6400.0f;
static constexpr float RiverStep = 200.0f;
static constexpr int32 RiverColumns = 5;

/** How many corners a waterfall has across and down */
static constexpr int32 FallColumns = 5;
static constexpr int32 FallRows = 17;

/** The outline of the lake inside Spline and its height; empty when it goes around nothing */
static TArray<FVector2> GetOutline(const MSplinePath& Spline, float& OutHeight)
{
    TArray<FVector2> Outline;
    OutHeight = LMathLibrary::MaxFloat;
    for (const FSplinePlace& Place : Spline.GetPlaces())
    {
        const FVector2 Point = FVector2(Place.Location.X, Place.Location.Y);
        OutHeight = LMathLibrary::Min(OutHeight, Place.Location.Z);
        if (Outline.IsEmpty() || (Point - Outline.Last()).LengthSquared() > 1.0f)
        {
            Outline.Add(Point);
        }
    }
    while (Outline.Num() > 1 && (Outline.Last() - Outline[0]).LengthSquared() <= 1.0f)
    {
        Outline.Pop();
    }
    if (Outline.Num() < 3)
    {
        Outline.Clear();
    }
    return Outline;
}

/** A hash of Places, continuing Seed */
static uint64 GetKey(uint64 Seed, TArrayView<const FSplinePlace> Places)
{
    TArray<float> Values;
    Values.Reserve(Places.Num() * 4);
    for (const FSplinePlace& Place : Places)
    {
        Values.Append({Place.Location.X, Place.Location.Y, Place.Location.Z, Place.Width});
    }
    return LHashLibrary::Floats(Seed, Values) | 1;
}

/** A corner of flat water at X and Y */
static FMeshVertex MakeFlat(float X, float Y)
{
    FMeshVertex Vertex;
    Vertex.Position = FVector(X, Y, 0.0f);
    Vertex.Normal = FVector::Up();
    Vertex.TextureCoordinate = FVector2(X, Y) * PerMeter;
    return Vertex;
}

/** How many whole parts there are in Count, at least 1 */
static int32 GetPartCount(float Count)
{
    return LMathLibrary::Max(static_cast<int32>(LMathLibrary::Ceil(Count)), 1);
}

/** The way across a spline that goes along Direction, level and of length 1 */
static FVector GetSide(const FVector& Direction)
{
    return FVector(-Direction.Y, Direction.X, 0.0f).GetSafeNormal();
}

TArray<FMeshPiece> FWaterBody::GetPieces(const FWaterSource&) const
{
    return {};
}

FMeshData FWaterBody::MakePiece(const FWaterSource&, int32) const
{
    return FMeshData();
}

bool FWaterBody::FindSurface(const FWaterSource&, FVector2, FWaterSurface&) const
{
    return false;
}

TArray<FMeshPiece> FWaterLake::GetPieces(const FWaterSource& Source) const
{
    float Height = 0.0f;
    const TArray<FVector2> Outline = GetOutline(Source.Spline, Height);
    if (Outline.IsEmpty())
    {
        return {};
    }
    FMeshPiece Piece;
    Piece.Key = GetKey(1, Source.Spline.GetPlaces());
    Piece.Origin = FVector(Outline[0].X, Outline[0].Y, Height);
    return {Piece};
}

FMeshData FWaterLake::MakePiece(const FWaterSource& Source, int32) const
{
    float Height = 0.0f;
    const TArray<FVector2> Outline = GetOutline(Source.Spline, Height);
    TArray<FMeshVertex> Vertices;
    for (const FVector2 Point : Outline)
    {
        Vertices.Add(MakeFlat(Point.X - Outline[0].X, Point.Y - Outline[0].Y));
    }
    return LWaterMeshesLibrary::Finish(MoveTemp(Vertices), LPolygonsLibrary::Fill(Outline));
}

bool FWaterLake::FindSurface(const FWaterSource& Source, FVector2 Point, FWaterSurface& Out) const
{
    float Height = 0.0f;
    const TArray<FVector2> Outline = GetOutline(Source.Spline, Height);
    if (!LPolygonsLibrary::IsInside(Outline, Point))
    {
        return false;
    }
    Out.Location = FVector(Point.X, Point.Y, Height);
    return true;
}

TArray<FMeshPiece> FWaterRectangle::GetPieces(const FWaterSource&) const
{
    const TArray<float> Values = {Size.X, Size.Y};
    FMeshPiece Piece;
    Piece.Key = LHashLibrary::Floats(2, Values) | 1;
    return {Piece};
}

FMeshData FWaterRectangle::MakePiece(const FWaterSource&, int32) const
{
    TArray<FMeshVertex> Corners;
    for (int32 Row = 0; Row <= RectangleSquares; ++Row)
    {
        for (int32 Column = 0; Column <= RectangleSquares; ++Column)
        {
            const float X = (static_cast<float>(Column) / static_cast<float>(RectangleSquares) - 0.5f) * Size.X;
            const float Y = (static_cast<float>(Row) / static_cast<float>(RectangleSquares) - 0.5f) * Size.Y;
            Corners.Add(MakeFlat(X, Y));
        }
    }
    return LWaterMeshesLibrary::MakeSheet(MoveTemp(Corners), RectangleSquares + 1);
}

bool FWaterRectangle::FindSurface(const FWaterSource&, FVector2 Point, FWaterSurface& Out) const
{
    Out.Location = FVector(Point.X, Point.Y, 0.0f);
    return LMathLibrary::Abs(Point.X) <= Size.X * 0.5f && LMathLibrary::Abs(Point.Y) <= Size.Y * 0.5f;
}

TArray<FSplinePlace> FWaterRiver::GetPlaces(const FWaterSource& Source, int32 Piece)
{
    // The same places in both pieces where two meet, so there is no gap
    const float Length = Source.Spline.GetLength();
    const int32 Pieces = GetPartCount(Length / RiverPiece);
    const int32 Steps = GetPartCount(Length / static_cast<float>(Pieces) / RiverStep);
    TArray<FSplinePlace> Places;
    for (int32 Step = 0; Step <= Steps; ++Step)
    {
        const float Share = static_cast<float>(Piece * Steps + Step) / static_cast<float>(Pieces * Steps);
        Places.Add(Source.Spline.GetPlace(Length * Share));
    }
    return Places;
}

TArray<FMeshPiece> FWaterRiver::GetPieces(const FWaterSource& Source) const
{
    TArray<FMeshPiece> Pieces;
    if (Source.Spline.IsEmpty() || Source.Spline.GetLength() < 1.0f)
    {
        return Pieces;
    }
    const int32 Count = GetPartCount(Source.Spline.GetLength() / RiverPiece);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const TArray<FSplinePlace> Places = GetPlaces(Source, Index);
        const TArray<float> Values = {Extra, Places[0].Along};
        FMeshPiece Piece;
        Piece.Key = LHashLibrary::Floats(GetKey(3, Places), Values) | 1;
        Piece.Origin = Places[0].Location;
        Pieces.Add(Piece);
    }
    return Pieces;
}

FMeshData FWaterRiver::MakePiece(const FWaterSource& Source, int32 Piece) const
{
    const TArray<FSplinePlace> Places = GetPlaces(Source, Piece);
    TArray<FMeshVertex> Corners;
    for (const FSplinePlace& Place : Places)
    {
        const FVector Side = GetSide(Place.Direction);
        const FVector Normal = FVector::CrossProduct(Place.Direction, Side).GetSafeNormal();
        const float Width = LMathLibrary::Max(Place.Width + 2.0f * Extra, 1.0f);
        for (int32 Column = 0; Column < RiverColumns; ++Column)
        {
            const float Across = (static_cast<float>(Column) / static_cast<float>(RiverColumns - 1) - 0.5f) * Width;
            FMeshVertex Vertex;
            Vertex.Position = Place.Location + Side * Across - Places[0].Location;
            Vertex.Normal = Normal.Z < 0.0f ? -Normal : Normal;
            Vertex.TextureCoordinate = FVector2(Across, Place.Along) * PerMeter;
            Corners.Add(Vertex);
        }
    }
    return LWaterMeshesLibrary::MakeSheet(MoveTemp(Corners), RiverColumns);
}

bool FWaterRiver::FindSurface(const FWaterSource& Source, FVector2 Point, FWaterSurface& Out) const
{
    if (Source.Spline.IsEmpty())
    {
        return false;
    }
    const FSplinePlace Place = Source.Spline.FindNearestFlat(Point);
    const FVector2 Away = Point - FVector2(Place.Location.X, Place.Location.Y);
    if (Away.Length() > Place.Width * 0.5f + Extra)
    {
        return false;
    }
    const FVector Normal = FVector::CrossProduct(Place.Direction, GetSide(Place.Direction)).GetSafeNormal();
    Out.Location = FVector(Point.X, Point.Y, Place.Location.Z);
    Out.Normal = Normal.Z < 0.0f ? -Normal : Normal;
    Out.Velocity = Place.Direction * Source.Flow;
    return true;
}

TArray<FMeshPiece> FWaterFall::GetPieces(const FWaterSource&) const
{
    const TArray<float> Values = {Width, Drop, Speed};
    FMeshPiece Piece;
    Piece.Key = LHashLibrary::Floats(4, Values) | 1;
    return {Piece};
}

FMeshData FWaterFall::MakePiece(const FWaterSource&, int32) const
{
    // Down the way that a stone falls which leaves the edge as fast
    const float Time = LMathLibrary::Sqrt(2.0f * Drop / Gravity);
    TArray<FMeshVertex> Corners;
    FVector Last;
    float Along = 0.0f;
    for (int32 Row = 0; Row < FallRows; ++Row)
    {
        const float Now = Time * static_cast<float>(Row) / static_cast<float>(FallRows - 1);
        const FVector Place = FVector(Speed * Now, 0.0f, -0.5f * Gravity * Now * Now);
        const FVector Way = FVector(Speed, 0.0f, -Gravity * Now).GetSafeNormal();
        Along += (Place - Last).Length();
        Last = Place;
        for (int32 Column = 0; Column < FallColumns; ++Column)
        {
            const float Across = (static_cast<float>(Column) / static_cast<float>(FallColumns - 1) - 0.5f) * Width;
            FMeshVertex Vertex;
            Vertex.Position = Place + FVector(0.0f, Across, 0.0f);
            Vertex.Normal = FVector(-Way.Z, 0.0f, Way.X);
            Vertex.TextureCoordinate = FVector2(Across, Along) * PerMeter;
            Corners.Add(Vertex);
        }
    }
    return LWaterMeshesLibrary::MakeSheet(MoveTemp(Corners), FallColumns);
}
