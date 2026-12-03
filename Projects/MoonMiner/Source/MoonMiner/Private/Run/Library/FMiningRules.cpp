#include "Run/Library/FMiningRules.h"

#include "Components/Data/Components.h"
#include "Run/Components/MiningComponents.h"
#include "World/FScenePlane.h"

FVector2 FMiningRules::GetPosition(MEntity Entity)
{
    return FScenePlane::Of(*Entity.GetWorld()).ToPlane(Entity.Get<FTransformComponent>().Local.Location);
}

FVector2 FMiningRules::GetPreviousPosition(MEntity Entity)
{
    return FScenePlane::Of(*Entity.GetWorld()).ToPlane(Entity.Get<FTransformComponent>().PreviousWorld.Location);
}

float FMiningRules::GetAngle(MEntity Entity)
{
    return FScenePlane::Of(*Entity.GetWorld()).ToPlaneAngle(Entity.Get<FTransformComponent>().Local.Rotation);
}

void FMiningRules::SetPosition(MEntity Entity, FVector2 Position)
{
    FTransformComponent& Transform = Entity.Get<FTransformComponent>();
    const FScenePlane Plane = FScenePlane::Of(*Entity.GetWorld());
    Transform.Local.Location = Plane.FromPlane(Position, Plane.GetDepth(Transform.Local.Location));
}

FTransform FMiningRules::MakeTransform(const FScenePlane& Plane, FVector2 Position, float Angle)
{
    return {Plane.FromPlane(Position), Plane.FromPlaneAngle(Angle), FVector::One()};
}

TArray<FOreRock> FMiningRules::MakeRocks(MRandomStream& Random, const FMiningRunSettings& Settings, const float (&Radii)[3], const int32 (&BaseOre)[3])
{
    TArray<FOreRock> Rocks;
    for (int32 Count = 0; Count < Settings.RockCount; ++Count)
    {
        FOreRock Rock;
        Rock.Size = static_cast<ERockSize>(Random.IntInRange(0, 2));
        Rock.Radius = Radii[static_cast<int32>(Rock.Size)];

        // A few tries to keep a gap to the other rocks; a crowded spot is fine after that
        for (int32 Attempt = 0; Attempt < 20; ++Attempt)
        {
            Rock.Position = RandomPointAwayFromBase(Random, Settings.WorldHalfSize, Settings.RockClearRadius);
            bool bTooClose = false;
            for (const FOreRock& Other : Rocks)
            {
                const float Gap = Rock.Radius + Other.Radius + Settings.RockSpacing;
                bTooClose = bTooClose || FVector2::DistanceSquared(Rock.Position, Other.Position) < Gap * Gap;
            }
            if (!bTooClose)
            {
                break;
            }
        }

        const float Distance = Rock.Position.Length();
        const float DistanceFraction = FMath::Clamp((Distance - Settings.RockClearRadius) / (Settings.WorldHalfSize - Settings.RockClearRadius), 0.0f, 1.0f);
        // Rocks at the world edge hold three times as much as those near the base
        const int32 Ore = BaseOre[static_cast<int32>(Rock.Size)];
        Rock.StartOre = Ore + static_cast<int32>(FMath::Floor(static_cast<float>(Ore) * 2.0f * DistanceFraction + 0.5f));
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
