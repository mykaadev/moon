#include "Terrain/Libraries/LTerrainOutlinesLibrary.h"

#include "Terrain/Components/CTerrainComponent.h"
#include "Terrain/Components/CTerrainModifierComponent.h"
#include "Terrain/Components/CTerrainVolumeComponent.h"
#include "Terrain/Libraries/LTerrainSurfaceLibrary.h"
#include "Terrain/Subsystems/STerrainSubsystem.h"
#include "World/Objects/MWorld.h"
#include "World/Splines/Components/CSplineComponent.h"

/** How far the lines around a modifier lie above the ground, in centimeters, and the most steps of one of them */
static constexpr float OutlineLift = 10.0f;
static constexpr int32 MostSteps = 200;

FEntity LTerrainOutlinesLibrary::FindTerrain(FEntity Entity)
{
    for (FEntity Each = Entity; Each.IsValid(); Each = Each.GetParent())
    {
        if (Each.HasComponent<CTerrainComponent>())
        {
            return Each;
        }
    }
    return FEntity();
}

/** The line Flat, seen from above, laid over Ground */
static TArray<FVector> LayOver(const FTerrainGround& Ground, const TArray<FVector2>& Flat)
{
    const FVector2 Cell = LTerrainSurfaceLibrary::GetCellSize(Ground);
    TArray<FVector> Line;
    for (int32 Index = 0; Index < Flat.Num(); ++Index)
    {
        const FVector2 From = Flat[LMathLibrary::Max(Index - 1, 0)];
        const FVector2 Way = Flat[Index] - From;
        const int32 Steps = LMathLibrary::Clamp(static_cast<int32>(Way.Length() / (Cell.X * 2.0f)), 1, MostSteps);
        for (int32 Step = 1; Step <= Steps; ++Step)
        {
            const FVector2 Point = From + Way * (static_cast<float>(Step) / static_cast<float>(Steps));
            Line.Add(FVector(Point.X, Point.Y, LTerrainSurfaceLibrary::SampleHeight(Ground, Point) + OutlineLift));
        }
    }
    return Line;
}

TArray<TArray<FVector>> LTerrainOutlinesLibrary::GetOutlines(FEntity Entity)
{
    TArray<TArray<FVector>> Lines;
    const CTerrainModifierComponent* const Modifier = Entity.IsValid() ? Entity.FindComponent<CTerrainModifierComponent>() : nullptr;
    const CTerrainVolumeComponent* const Volume = Entity.IsValid() ? Entity.FindComponent<CTerrainVolumeComponent>() : nullptr;
    if (Modifier == nullptr && Volume == nullptr)
    {
        return Lines;
    }
    const FEntity Terrain = FindTerrain(Entity.GetParent());
    const STerrainSubsystem* const Terrains = Terrain.IsValid() ? Terrain.GetWorld()->FindSubsystem<STerrainSubsystem>() : nullptr;
    const TSharedPtr<const FTerrainGround> Ground = Terrains != nullptr ? Terrains->FindGround(Terrain) : TSharedPtr<const FTerrainGround>();
    if (!Ground.IsValid())
    {
        return Lines;
    }
    const FTransform Space = Terrain.ComputeWorldTransform();
    FTerrainAreaSource Source;
    Source.Space = Entity.ComputeWorldTransform().GetRelativeTo(Space);
    if (const CSplineComponent* const Spline = Entity.FindComponent<CSplineComponent>())
    {
        Source.Spline = MSplinePath(*Spline, Source.Space);
    }
    if (Volume != nullptr && Volume->Shape.Get() != nullptr)
    {
        Lines = Volume->Shape.Get()->GetOutlines(Source);
    }
    else if (Modifier != nullptr && Modifier->Area.Get() != nullptr)
    {
        for (const TArray<FVector2>& Flat : Modifier->Area.Get()->GetOutlines(Source))
        {
            Lines.Add(LayOver(*Ground, Flat));
        }
    }
    for (TArray<FVector>& Line : Lines)
    {
        for (FVector& Point : Line)
        {
            Point = Space.TransformPosition(Point);
        }
    }
    return Lines;
}
