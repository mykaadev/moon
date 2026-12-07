#include "Terrain/Library/FScatterRules.h"

#include "Math/MRandomStream.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/Library/FAreas.h"
#include "Terrain/Library/FTerrainChunks.h"

// The most cells one scatter tries
static constexpr int64 MaxCells = 4000000;

float FScatterRules::Evaluate(const FScatterRule& Rule, float SlopeDegrees, FVector2 Point, int32 Seed)
{
    const float Value =
        Rule.Kind == EScatterRule::Slope ? SlopeDegrees : Noise(Point, FMath::Max(Rule.NoiseSize, 1.0f), Seed);
    if (Value < Rule.Range.X || Value > Rule.Range.Y)
    {
        return 0.0f;
    }
    const float Span = Rule.Range.Y - Rule.Range.X;
    const float Alpha = Span > FMath::SmallNumber ? (Value - Rule.Range.X) / Span : 0.0f;
    return FMath::Lerp(Rule.Factor.X, Rule.Factor.Y, Alpha);
}

float FScatterRules::GetFactor(TArrayView<const FScatterRule> Rules, float SlopeDegrees, FVector2 Point, int32 Seed)
{
    float Factor = 1.0f;
    for (int32 Index = 0; Index < Rules.Num() && Factor > 0.0f; ++Index)
    {
        Factor *= Evaluate(
            Rules[Index], SlopeDegrees, Point, Seed ^ static_cast<int32>(static_cast<uint32>(Index) * 0x9E3779B9u));
    }
    return Factor;
}

float FScatterRules::GetMaxBoost(TArrayView<const FScatterRule> Rules)
{
    float Boost = 1.0f;
    for (const FScatterRule& Rule : Rules)
    {
        Boost *= FMath::Max(FMath::Max(Rule.Factor.X, Rule.Factor.Y), 1.0f);
    }
    return Boost;
}

uint64 FScatterRules::CellSeed(int32 Seed, int32 X, int32 Y)
{
    return HashCombine(
        HashCombine(static_cast<uint64>(static_cast<uint32>(Seed)) | 0x5CA7000000000000ull, static_cast<uint32>(X)),
        static_cast<uint32>(Y));
}

uint64 FScatterRules::CellKey(int32 X, int32 Y)
{
    return (static_cast<uint64>(static_cast<uint32>(X)) << 32) | static_cast<uint32>(Y);
}

FScatterPlacement FScatterRules::Place(const FScatterComponent& Settings, const FTransform& Area,
    const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, TArrayView<const FAreaCapsule> Clear,
    float DensityScale)
{
    FScatterPlacement Placed;
    const float Density = Settings.Density * DensityScale;
    if (Density <= 0.0f || PickMesh(Settings, 0.0f) == IndexNone || Settings.Size.X <= 0.0f || Settings.Size.Y <= 0.0f
        || Heights.Width < 2 || Heights.Height < 2)
    {
        return Placed;
    }
    const TOptional<FCells> Found = GetCells(Settings, Area, Size, Density);
    if (!Found.IsSet())
    {
        return Placed;
    }

    const FCells& Cells = Found.GetValue();
    Placed.bCapped = Cells.bCapped;
    for (int32 Y = Cells.FirstY; Y <= Cells.LastY; ++Y)
    {
        for (int32 X = Cells.FirstX; X <= Cells.LastX; ++X)
        {
            ++Placed.Candidates;

            // Every cell draws the same numbers in the same order, so a change to one rule moves few meshes
            MRandomStream Random(CellSeed(Settings.Seed, X, Y));
            const float PointX = (static_cast<float>(X) + Random.Fraction()) * Cells.Size;
            const FVector2 Point{PointX, (static_cast<float>(Y) + Random.Fraction()) * Cells.Size};
            const float Keep = Random.Fraction();
            const float Choice = Random.Fraction();
            const float SizeAlpha = Random.Fraction();
            const float Yaw = Random.FloatInRange(0.0f, 2.0f * FMath::Pi);
            const float TiltDirection = Random.FloatInRange(0.0f, 2.0f * FMath::Pi);
            const float Tilt = FMath::DegreesToRadians(Random.FloatInRange(0.0f, Settings.MaxTilt));
            const FVector Shape{
                Random.FloatInRange(-1.0f, 1.0f), Random.FloatInRange(-1.0f, 1.0f), Random.FloatInRange(-1.0f, 1.0f)};

            // The cell keeps a mesh as often as the density here allows
            FVector Normal;
            const float Factor = GetDensityFactor(Settings, Area, Heights, Size, HeightRange, Clear, Point, Normal);
            if (Factor <= 0.0f || Keep >= Density * Factor * Cells.SquareMeters)
            {
                continue;
            }
            const int32 Kind = PickMesh(Settings, Choice);
            const FScatterMesh& Mesh = Settings.Meshes[Kind];

            // Turned about its own up, leaned at random, then stood on the ground as GroundAlignment says
            const FVector Scales = GetScale(Settings, Mesh, SizeAlpha, Shape);
            const FVector Up =
                (FVector::Up() * (1.0f - Settings.GroundAlignment) + Normal * Settings.GroundAlignment).GetSafeNormal();
            const FVector LeanAxis{FMath::Cos(TiltDirection), FMath::Sin(TiltDirection), 0.0f};
            const FQuat Turn = FQuat::FromTo(FVector::Up(), Up);
            const FQuat Rotation =
                Turn * FQuat::FromAxisAngle(LeanAxis, Tilt) * FQuat::FromAxisAngle(FVector::Up(), Yaw);
            const FVector Ground{Point.X, Point.Y, FTerrainChunks::SampleHeight(Heights, Size, HeightRange, Point)};
            const FTransform Transform{
                .Location = Ground - Up * (Mesh.Sink * Scales.Z), .Rotation = Rotation, .Scale = Scales};
            Placed.Points.Add({.Key = CellKey(X, Y), .Mesh = Kind, .Transform = Transform});
        }
    }
    Placed.Points.Sort([](const FScatterPoint& Left, const FScatterPoint& Right)
    {
        return Left.Key < Right.Key;
    });
    return Placed;
}

TOptional<FScatterRules::FCells> FScatterRules::GetCells(
    const FScatterComponent& Settings, const FTransform& Area, FVector2 Size, float Density)
{
    // The rectangle's corners in the terrain's space, clipped to the terrain
    const FVector2 Half = Settings.Size * 0.5f;
    const FVector First = Area.TransformPosition({-Half.X, -Half.Y, 0.0f});
    FVector2 Low{First.X, First.Y};
    FVector2 High = Low;
    for (const FVector2 Corner :
        {FVector2{-Half.X, -Half.Y}, FVector2{Half.X, -Half.Y}, FVector2{-Half.X, Half.Y}, FVector2{Half.X, Half.Y}})
    {
        const FVector Placed = Area.TransformPosition({Corner.X, Corner.Y, 0.0f});
        Low = {FMath::Min(Low.X, Placed.X), FMath::Min(Low.Y, Placed.Y)};
        High = {FMath::Max(High.X, Placed.X), FMath::Max(High.Y, Placed.Y)};
    }
    Low = {FMath::Max(Low.X, -Size.X * 0.5f), FMath::Max(Low.Y, -Size.Y * 0.5f)};
    High = {FMath::Min(High.X, Size.X * 0.5f), FMath::Min(High.Y, Size.Y * 0.5f)};
    if (High.X <= Low.X || High.Y <= Low.Y)
    {
        return {};
    }

    // One cell per mesh at the highest density the rules allow, in centimeters, snapped down to a power of two so a small
    // change to the density keeps every cell and its key; never more than MaxCells of them, which caps the density
    const float MaxBoost = GetMaxBoost(Settings.Rules);
    const float Covered = (High.X - Low.X) * (High.Y - Low.Y);
    FCells Cells;
    Cells.Size = FMath::Max(FMath::FloorToPowerOfTwo(100.0f / FMath::Sqrt(Density * MaxBoost)),
        FMath::CeilToPowerOfTwo(FMath::Sqrt(Covered / static_cast<float>(MaxCells))));
    Cells.SquareMeters = Cells.Size * Cells.Size * 1.0e-4f;
    Cells.bCapped = Density * MaxBoost * Cells.SquareMeters > 1.0f;
    Cells.FirstX = static_cast<int32>(FMath::Floor(Low.X / Cells.Size));
    Cells.LastX = static_cast<int32>(FMath::Floor(High.X / Cells.Size));
    Cells.FirstY = static_cast<int32>(FMath::Floor(Low.Y / Cells.Size));
    Cells.LastY = static_cast<int32>(FMath::Floor(High.Y / Cells.Size));
    return Cells;
}

float FScatterRules::GetDensityFactor(const FScatterComponent& Settings, const FTransform& Area,
    const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, TArrayView<const FAreaCapsule> Clear,
    FVector2 Point, FVector& OutNormal)
{
    OutNormal = FVector::Up();
    if (!FTerrainChunks::IsOnTerrain(Size, Point) || FTerrainChunks::IsHole(Heights, Size, Point))
    {
        return 0.0f;
    }

    // The rectangle's rim, the areas', then the rules' factors
    const float Rim = GetRimFactor(Settings, Area, Point);
    if (Rim <= 0.0f)
    {
        return 0.0f;
    }
    const float Areas = FAreas::GetDensityFactor(Clear, Point);
    if (Areas <= 0.0f)
    {
        return 0.0f;
    }
    OutNormal = FTerrainChunks::SampleNormal(Heights, Size, HeightRange, Point);
    const float Slope = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(OutNormal.Z, -1.0f, 1.0f)));
    return Rim * Areas * GetFactor(Settings.Rules, Slope, Point, Settings.Seed);
}

float FScatterRules::GetRimFactor(const FScatterComponent& Settings, const FTransform& Area, FVector2 Point)
{
    // Inside the rectangle, thinning toward its rim when it is round
    const FVector2 Half = Settings.Size * 0.5f;
    const FVector InArea = Area.InverseTransformPosition({Point.X, Point.Y, 0.0f});
    if (FMath::Abs(InArea.X) > Half.X || FMath::Abs(InArea.Y) > Half.Y)
    {
        return 0.0f;
    }
    const float FromCenter =
        FVector2{InArea.X / FMath::Max(Half.X, 1.0f), InArea.Y / FMath::Max(Half.Y, 1.0f)}.Length();
    return Settings.Falloff > 0.0f ? FMath::Clamp((1.0f - FromCenter) / Settings.Falloff, 0.0f, 1.0f) : 1.0f;
}

FVector FScatterRules::GetScale(
    const FScatterComponent& Settings, const FScatterMesh& Mesh, float SizeAlpha, const FVector& Shape)
{
    // Sizes spread evenly in steps of doubling, so small and large ones both show
    const float MinScale = FMath::Max(Mesh.MinScale, 0.01f);
    const float Scale =
        MinScale * FMath::Pow(FMath::Max(Mesh.MaxScale, MinScale) / MinScale, FMath::Pow(SizeAlpha, Settings.SizeBias));
    return (FVector::One() + Shape * Settings.ShapeVariation) * Scale;
}

int32 FScatterRules::PickMesh(const FScatterComponent& Settings, float Choice)
{
    float Total = 0.0f;
    for (const FScatterMesh& Kind : Settings.Meshes)
    {
        Total += Kind.Mesh.IsValid() ? FMath::Max(Kind.Weight, 0.0f) : 0.0f;
    }
    if (Total <= 0.0f)
    {
        return IndexNone;
    }
    float Remaining = Choice * Total;
    int32 Last = IndexNone;
    for (int32 Index = 0; Index < Settings.Meshes.Num(); ++Index)
    {
        const FScatterMesh& Kind = Settings.Meshes[Index];
        if (!Kind.Mesh.IsValid() || Kind.Weight <= 0.0f)
        {
            continue;
        }
        Last = Index;
        Remaining -= Kind.Weight;
        if (Remaining < 0.0f)
        {
            return Index;
        }
    }
    return Last;
}

float FScatterRules::Noise(FVector2 Point, float Size, int32 Seed)
{
    // Random values on the corners of a grid, blended smoothly between them and squared, so
    // clumps are rarer than the bare ground between them
    const float X = Point.X / Size;
    const float Y = Point.Y / Size;
    const float CellX = FMath::Floor(X);
    const float CellY = FMath::Floor(Y);
    const int32 Left = static_cast<int32>(CellX);
    const int32 Bottom = static_cast<int32>(CellY);
    const float FractionX = X - CellX;
    const float FractionY = Y - CellY;
    const float AlphaX = FractionX * FractionX * (3.0f - 2.0f * FractionX);
    const float AlphaY = FractionY * FractionY * (3.0f - 2.0f * FractionY);
    const float Lower = FMath::Lerp(HashCorner(Left, Bottom, Seed), HashCorner(Left + 1, Bottom, Seed), AlphaX);
    const float Upper = FMath::Lerp(HashCorner(Left, Bottom + 1, Seed), HashCorner(Left + 1, Bottom + 1, Seed), AlphaX);
    const float Value = FMath::Lerp(Lower, Upper, AlphaY);
    return Value * Value;
}

float FScatterRules::HashCorner(int32 X, int32 Y, int32 Seed)
{
    // Mixes the corner's coordinates and the seed until every bit depends on all three
    uint32 Hash = static_cast<uint32>(X) * 0x8DA6B343u ^ static_cast<uint32>(Y) * 0xD8163841u
        ^ static_cast<uint32>(Seed) * 0xCB1AB31Fu;
    Hash ^= Hash >> 16;
    Hash *= 0x7FEB352Du;
    Hash ^= Hash >> 15;
    Hash *= 0x846CA68Bu;
    Hash ^= Hash >> 16;
    return static_cast<float>(Hash >> 8) / static_cast<float>(1u << 24);
}
