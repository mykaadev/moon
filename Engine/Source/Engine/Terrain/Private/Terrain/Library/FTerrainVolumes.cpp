#include "Terrain/Library/FTerrainVolumes.h"

#include "Meshes/Library/FMeshes.h"
#include "Misc/Library/FHash.h"
#include "Noise/Library/FNoise.h"
#include "Reflection/Library/FPropertyText.h"
#include "Terrain/Library/FTerrainSculpts.h"
#include "Terrain/Library/FTerrainSurface.h"

/** The most times that the ground around volumes is finer than its samples lie */
static constexpr int32 MostFiner = 8;

/** How many cells beyond where a volume can change the ground still count as its own */
static constexpr float SpareCells = 2.0f;

/** How many layers the bumps of rough walls have at most, and how many cells the finest are wide at least */
static constexpr int32 MostOctaves = 4;
static constexpr float LeastBump = 2.0f;

/** The most steps that a line takes through the volumes, and how often its last step is halved */
static constexpr int32 MostSteps = 20000;
static constexpr int32 Halvings = 10;

/** A hash of all that Place is made from */
static uint64 HashPlace(const FTerrainVolumePlace& Place)
{
    // The shape on its own, by the name of its struct, as a type that no module registered has no other
    FTerrainVolumeComponent Rest = Place.Values;
    Rest.Shape.Reset();
    const FStructInfo& Shape = *Place.Values.Shape.GetStruct();
    const uint64 ShapeSeed = HashCombine(Shape.Name.GetTypeHash(), FPropertyText::Write(Shape, Place.Values.Shape.GetAddress()).GetTypeHash());
    const FString Text = FPropertyText::Write(FReflection::GetStruct<FTerrainVolumeComponent>(), &Rest);
    const FTransform& Space = Place.Source.Space;
    TArray<float> Values = {Space.Location.X, Space.Location.Y, Space.Location.Z, Space.Rotation.X, Space.Rotation.Y,
        Space.Rotation.Z, Space.Rotation.W, Space.Scale.X, Space.Scale.Y, Space.Scale.Z};
    for (const FSplinePlace& Each : Place.Source.Spline.GetPlaces())
    {
        Values.Append(TArray<float>{Each.Location.X, Each.Location.Y, Each.Location.Z, Each.Width});
    }
    return FHash::Floats(HashCombine(ShapeSeed, Text.GetTypeHash()), Values);
}

TSharedPtr<const FTerrainVolumeSet> FTerrainVolumes::Make(
    const FTerrainGround& Ground, TArray<FTerrainVolumePlace> Places, float Detail, int32 Layers)
{
    FTerrainVolumeSet Set;
    const FVector2 Samples = FTerrainSurface::GetCellSize(Ground);
    const float Finest = FMath::Min(Samples.X, Samples.Y);
    Set.Finer = FMath::Clamp(static_cast<int32>(FMath::Ceil(Finest / FMath::Max(Detail, 1.0f) - 0.01f)), 1, MostFiner);
    Set.Cell = Finest / static_cast<float>(Set.Finer);
    for (FTerrainVolumePlace& Place : Places)
    {
        const FTerrainShape* const Shape = Place.Values.Shape.Get();
        if (Shape == nullptr || !Shape->GetBounds(Place.Source, Place.Min, Place.Max))
        {
            continue;
        }
        const float More = FMath::Max(Place.Values.Blend, 0.0f) + FMath::Max(Place.Values.Roughness, 0.0f) + Set.Cell * SpareCells;
        Place.Min -= FVector::One() * More;
        Place.Max += FVector::One() * More;
        Place.Values.Surface = Place.Values.Surface > Layers ? 0 : FMath::Max(Place.Values.Surface, 0);
        Place.Key = HashPlace(Place);
        if (Place.Values.Surface > 0)
        {
            Set.Surfaces.AddUnique(Place.Values.Surface);
        }
        Set.Places.Add(MoveTemp(Place));
    }
    if (Set.Places.IsEmpty())
    {
        return {};
    }
    Set.Surfaces.Sort();
    const TArray<float> Grid = {Set.Cell, static_cast<float>(Set.Finer)};
    Set.Key = FHash::Floats(1, Grid);
    for (const int32 Surface : Set.Surfaces)
    {
        Set.Key = HashCombine(Set.Key, static_cast<uint64>(Surface));
    }
    for (const FTerrainVolumePlace& Place : Set.Places)
    {
        Set.Key = HashCombine(Set.Key, Place.Key);
    }
    return MakeShared<const FTerrainVolumeSet>(MoveTemp(Set));
}

void FTerrainVolumes::Measure(
    const FTerrainVolumePlace& Place, float Cell, TArrayView<const FVector> Points, TArray<float>& OutDistances)
{
    OutDistances.SetNum(Points.Num());
    Place.Values.Shape.Get()->Measure(Place.Source, Points, OutDistances);
    const float Rough = Place.Values.Roughness;
    if (Rough <= 0.0f)
    {
        return;
    }
    FNoiseSettings Settings;
    Settings.Scale = FMath::Max(Place.Values.Bumps, 1.0f);
    Settings.Octaves = 1;
    while (Settings.Octaves < MostOctaves
        && Settings.Scale >= Cell * LeastBump * static_cast<float>(1 << Settings.Octaves))
    {
        ++Settings.Octaves;
    }

    // Only near the walls, as farther away the bumps change nothing
    const float Near = Rough + Place.Values.Blend + Cell * SpareCells;
    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        if (FMath::Abs(OutDistances[Index]) < Near)
        {
            OutDistances[Index] += FNoise::Sample(Settings, 0, Points[Index]) * Rough;
        }
    }
}

float FTerrainVolumes::Combine(const FTerrainVolumeComponent& Values, float Solid, float Distance, float& OutKept)
{
    // Digging keeps the lesser of the field and the distance, adding the greater of the field and the depth in the shape
    const bool bAdd = Values.Use == ETerrainVolumeUse::Add;
    const float Before = bAdd ? -Solid : Solid;
    const float Blend = Values.Blend;
    const float Apart = Distance - Before;
    if (Blend <= 0.0f || FMath::Abs(Apart) >= Blend)
    {
        OutKept = Apart >= 0.0f ? 1.0f : 0.0f;
        return Apart >= 0.0f ? Solid : (bAdd ? -Distance : Distance);
    }
    OutKept = 0.5f + 0.5f * Apart / Blend;
    const float Close = (Blend - FMath::Abs(Apart)) / Blend;
    const float Least = FMath::Min(Before, Distance) - Close * Close * Blend * 0.25f;
    return bAdd ? -Least : Least;
}

float FTerrainVolumes::Sample(const FTerrainGround& Ground, const FVector& Point, bool& bOutChanged)
{
    float Solid = FTerrainSurface::SampleHeight(Ground, FVector2(Point.X, Point.Y)) - Point.Z;
    bOutChanged = false;
    if (!Ground.Volumes.IsValid())
    {
        return Solid;
    }
    TArray<float> Distances;
    for (const FTerrainVolumePlace& Place : Ground.Volumes->Places)
    {
        const bool bIn = Point.X >= Place.Min.X && Point.Y >= Place.Min.Y && Point.Z >= Place.Min.Z
            && Point.X <= Place.Max.X && Point.Y <= Place.Max.Y && Point.Z <= Place.Max.Z;
        if (!bIn)
        {
            continue;
        }
        Measure(Place, Ground.Volumes->Cell, TArrayView<const FVector>(&Point, 1), Distances);
        float Kept = 1.0f;
        const float Next = Combine(Place.Values, Solid, Distances[0], Kept);
        bOutChanged = bOutChanged || Next != Solid;
        Solid = Next;
    }
    return Solid;
}

TOptional<float> FTerrainVolumes::Raycast(
    const FTerrainGround& Ground, const FVector& Start, const FVector& Direction, float MaxDistance)
{
    const float Speed = Direction.Length();
    if (!Ground.Volumes.IsValid() || Speed <= 0.0f)
    {
        return {};
    }

    // Where the line is in a box, it goes on in steps smaller than what the walls are made from
    const FVector Inverse = FMeshes::GetInverse(Direction);
    const float Step = Ground.Volumes->Cell * 0.5f / Speed;
    float Nearest = MaxDistance;
    for (const FTerrainVolumePlace& Place : Ground.Volumes->Places)
    {
        const TOptional<float> Enter = FMeshes::IntersectBox(Start, Inverse, Place.Min, Place.Max, Nearest);
        if (!Enter.IsSet())
        {
            continue;
        }
        const FVector Size = Place.Max - Place.Min;
        const float End = FMath::Min(*Enter + Size.Length() / Speed, Nearest);
        bool bChanged = false;
        float Before = *Enter;
        bool bSolid = Sample(Ground, Start + Direction * Before, bChanged) > 0.0f;
        for (int32 Index = 1; Index < MostSteps && Before < End; ++Index)
        {
            const float Now = FMath::Min(*Enter + Step * static_cast<float>(Index), End);
            const bool bNow = Sample(Ground, Start + Direction * Now, bChanged) > 0.0f;
            if (bNow && !bSolid)
            {
                float Air = Before;
                float Rock = Now;
                for (int32 Each = 0; Each < Halvings; ++Each)
                {
                    const float Middle = (Air + Rock) * 0.5f;
                    (Sample(Ground, Start + Direction * Middle, bChanged) > 0.0f ? Rock : Air) = Middle;
                }

                // What no volume changed is the ground itself, which has its own triangles
                (void)Sample(Ground, Start + Direction * Rock, bChanged);
                if (bChanged)
                {
                    Nearest = FMath::Min(Nearest, Air);
                    break;
                }
            }
            bSolid = bNow;
            Before = Now;
        }
    }
    return Nearest < MaxDistance ? TOptional<float>(Nearest) : TOptional<float>();
}

void FTerrainVolumes::GetBox(const FTerrainGround& Ground, const FTerrainRect& Rect, FVector2& OutMin, FVector2& OutMax)
{
    const FVector First = FTerrainSurface::GetBasePoint(Ground, Rect.Column, Rect.Row);
    const FVector Last =
        FTerrainSurface::GetBasePoint(Ground, Rect.Column + Rect.Columns - 1, Rect.Row + Rect.Rows - 1);
    const float Reach = Ground.Sculpt.IsValid() ? FTerrainSculpts::GetReach(*Ground.Sculpt, Rect) : 0.0f;
    OutMin = FVector2(FMath::Min(First.X, Last.X) - Reach, FMath::Min(First.Y, Last.Y) - Reach);
    OutMax = FVector2(FMath::Max(First.X, Last.X) + Reach, FMath::Max(First.Y, Last.Y) + Reach);
}

bool FTerrainVolumes::Touches(const FTerrainVolumePlace& Place, FVector2 Min, FVector2 Max)
{
    return Place.Min.X <= Max.X && Place.Max.X >= Min.X && Place.Min.Y <= Max.Y && Place.Max.Y >= Min.Y;
}

uint64 FTerrainVolumes::GetKey(uint64 Seed, const FTerrainVolumeSet& Set, FVector2 Min, FVector2 Max)
{
    bool bAny = false;
    uint64 Key = Seed;
    for (const FTerrainVolumePlace& Place : Set.Places)
    {
        if (Touches(Place, Min, Max))
        {
            bAny = true;
            Key = HashCombine(Key, Place.Key);
        }
    }
    if (!bAny)
    {
        return Seed;
    }

    // The surfaces say which material each wall names
    for (const int32 Surface : Set.Surfaces)
    {
        Key = HashCombine(Key, static_cast<uint64>(Surface));
    }
    const TArray<float> Grid = {Set.Cell, static_cast<float>(Set.Finer)};
    return FHash::Floats(Key, Grid);
}
