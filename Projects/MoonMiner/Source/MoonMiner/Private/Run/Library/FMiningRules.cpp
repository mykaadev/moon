#include "Run/Library/FMiningRules.h"

#include "Components/Data/Components.h"
#include "Run/Components/MiningComponents.h"
#include "World/FScenePlane.h"

FVector2 FMiningRules::GetPosition(MEntity Entity)
{
    return FScenePlane::Of(*Entity.GetWorld()).ToPlane(Entity.GetComponent<FTransformComponent>().Local.Location);
}

FVector2 FMiningRules::GetPreviousPosition(MEntity Entity)
{
    return FScenePlane::Of(*Entity.GetWorld()).ToPlane(Entity.GetComponent<FTransformComponent>().PreviousWorld.Location);
}

float FMiningRules::GetAngle(MEntity Entity)
{
    return FScenePlane::Of(*Entity.GetWorld()).ToPlaneAngle(Entity.GetComponent<FTransformComponent>().Local.Rotation);
}

void FMiningRules::SetPosition(MEntity Entity, FVector2 Position)
{
    FTransformComponent& Transform = Entity.EditComponent<FTransformComponent>();
    const FScenePlane Plane = FScenePlane::Of(*Entity.GetWorld());
    Transform.Local.Location = Plane.FromPlane(Position, Plane.GetDepth(Transform.Local.Location));
}

FTransform FMiningRules::MakeTransform(const FScenePlane& Plane, FVector2 Position, float Angle)
{
    return {Plane.FromPlane(Position), Plane.FromPlaneAngle(Angle), FVector::One()};
}

TArray<FOreRock> FMiningRules::MakeRocks(MRandomStream& Random, const FMiningRunSettings& Settings,
    const FRockSizes& Sizes)
{
    TArray<FOreRock> Rocks;
    Rocks.Reserve(Settings.RockCount);

    // The rocks placed so far, by cells as wide as the widest gap, so a new rock is checked only against its neighbors
    float LargestRadius = 0.0f;
    for (const FRockSize& Size : Sizes)
    {
        LargestRadius = FMath::Max(LargestRadius, Size.Radius);
    }
    const float CellSize = FMath::Max(2.0f * LargestRadius + Settings.RockSpacing, 1.0f);
    const int32 Cells = FMath::Max(1, static_cast<int32>(FMath::Ceil(2.0f * Settings.WorldHalfSize / CellSize)));
    TArray<TArray<int32>> Grid;
    Grid.SetNum(Cells * Cells);
    const auto GetCell = [&Settings, CellSize, Cells](float Coordinate)
    {
        const int32 Cell = static_cast<int32>(FMath::Floor((Coordinate + Settings.WorldHalfSize) / CellSize));
        return FMath::Clamp(Cell, 0, Cells - 1);
    };

    for (int32 Count = 0; Count < Settings.RockCount; ++Count)
    {
        FOreRock Rock;
        Rock.Size = static_cast<ERockSize>(Random.IntInRange(0, Sizes.Num() - 1));
        Rock.Radius = Sizes[static_cast<int32>(Rock.Size)].Radius;

        // A few tries to keep a gap to the other rocks; a crowded spot is fine after that
        for (int32 Attempt = 0; Attempt < 20; ++Attempt)
        {
            Rock.Position = RandomPointAwayFromBase(Random, Settings.WorldHalfSize, Settings.RockClearRadius);
            const int32 CellX = GetCell(Rock.Position.X);
            const int32 CellY = GetCell(Rock.Position.Y);
            bool bTooClose = false;
            for (int32 Y = FMath::Max(CellY - 1, 0); Y <= FMath::Min(CellY + 1, Cells - 1) && !bTooClose; ++Y)
            {
                for (int32 X = FMath::Max(CellX - 1, 0); X <= FMath::Min(CellX + 1, Cells - 1) && !bTooClose; ++X)
                {
                    for (const int32 Other : Grid[Y * Cells + X])
                    {
                        const float Gap = Rock.Radius + Rocks[Other].Radius + Settings.RockSpacing;
                        if (FVector2::DistanceSquared(Rock.Position, Rocks[Other].Position) < Gap * Gap)
                        {
                            bTooClose = true;
                            break;
                        }
                    }
                }
            }
            if (!bTooClose)
            {
                break;
            }
        }
        Grid[GetCell(Rock.Position.Y) * Cells + GetCell(Rock.Position.X)].Add(Rocks.Num());

        const float Distance = Rock.Position.Length();
        const float ClearWidth = Settings.WorldHalfSize - Settings.RockClearRadius;
        const float DistanceFraction = FMath::Clamp((Distance - Settings.RockClearRadius) / ClearWidth, 0.0f, 1.0f);
        // Rocks at the world edge hold three times as much as those near the base
        const int32 Ore = Sizes[static_cast<int32>(Rock.Size)].BaseOre;
        const float ExtraOre = static_cast<float>(Ore) * 2.0f * DistanceFraction;
        Rock.StartOre = Ore + static_cast<int32>(FMath::Floor(ExtraOre + 0.5f));
        Rock.Ore = Rock.StartOre;

        Rock.Velocity = FVector2::FromAngle(Random.FloatInRange(0.0f, 2.0f * FMath::Pi)) * Random.FloatInRange(0.0f, Settings.RockMaxDrift);
        Rock.Angle = Random.FloatInRange(0.0f, 2.0f * FMath::Pi);
        Rock.SpinRate = Random.FloatInRange(-0.4f, 0.4f);
        Rock.PreviousPosition = Rock.Position;
        Rocks.Add(Rock);
    }
    return Rocks;
}

TArray<FDebris> FMiningRules::MakeDebris(MRandomStream& Random, const FMiningRunSettings& Settings)
{
    TArray<FDebris> Debris;
    for (int32 Count = 0; Count < Settings.DebrisCount; ++Count)
    {
        FDebris Piece;
        Piece.Position = RandomPointAwayFromBase(Random, Settings.WorldHalfSize, Settings.RockClearRadius + 300.0f);
        Piece.PreviousPosition = Piece.Position;
        Piece.Velocity = FVector2::FromAngle(Random.FloatInRange(0.0f, 2.0f * FMath::Pi)) * Random.FloatInRange(Settings.DebrisMinSpeed, Settings.DebrisMaxSpeed);
        Piece.Angle = Random.FloatInRange(0.0f, 2.0f * FMath::Pi);
        Piece.SpinRate = Random.FloatInRange(-3.0f, 3.0f);
        Debris.Add(Piece);
    }
    return Debris;
}

FVector2 FMiningRules::RandomPointAwayFromBase(MRandomStream& Random, float HalfSize, float MinDistance)
{
    const float Edge = HalfSize - 150.0f;
    while (true)
    {
        const FVector2 Point{Random.FloatInRange(-Edge, Edge), Random.FloatInRange(-Edge, Edge)};
        if (Point.LengthSquared() >= MinDistance * MinDistance)
        {
            return Point;
        }
    }
}
