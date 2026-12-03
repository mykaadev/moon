#include "Run/Library/FMiningRules.h"

#include "Components/Data/Components.h"
#include "Run/MMiningRun.h"
#include "World/Library/FTopDownPlane.h"

FVector2 FMiningRules::GetPosition(MEntity Entity)
{
    return FTopDownPlane::ToPlane(Entity.Get<FTransformComponent>().Local.Location);
}

FVector2 FMiningRules::GetPreviousPosition(MEntity Entity)
{
    return FTopDownPlane::ToPlane(Entity.Get<FTransformComponent>().PreviousWorld.Location);
}

float FMiningRules::GetAngle(MEntity Entity)
{
    return FTopDownPlane::ToPlaneAngle(Entity.Get<FTransformComponent>().Local.Rotation);
}

void FMiningRules::SetPosition(MEntity Entity, FVector2 Position)
{
    FTransformComponent& Transform = Entity.Get<FTransformComponent>();
    Transform.Local.Location = FTopDownPlane::FromPlane(Position, Transform.Local.Location.Z);
}

FTransform FMiningRules::MakeTransform(FVector2 Position, float Angle)
{
    return {FTopDownPlane::FromPlane(Position), FTopDownPlane::FromPlaneAngle(Angle), FVector::One()};
}

TArray<FOreRock> FMiningRules::MakeRocks(MRandomStream& Random)
{
    // Base ore of a small, medium and large rock. Rocks at the world edge hold three times as much
    static constexpr int32 BaseOre[] = {2, 4, 6};
    static constexpr float Radii[] = {45.0f, 75.0f, 105.0f};

    TArray<FOreRock> Rocks;
    for (int32 Count = 0; Count < MMiningRun::RockCount; ++Count)
    {
        FOreRock Rock;
        Rock.Size = static_cast<ERockSize>(Random.IntInRange(0, 2));
        Rock.Radius = Radii[static_cast<int32>(Rock.Size)];

        // A few tries to keep a gap to the other rocks; a crowded spot is fine after that
        for (int32 Attempt = 0; Attempt < 20; ++Attempt)
        {
            Rock.Position = RandomPointAwayFromBase(Random, MMiningRun::RockClearRadius);
            bool bTooClose = false;
            for (const FOreRock& Other : Rocks)
            {
                const float Gap = Rock.Radius + Other.Radius + MMiningRun::RockSpacing;
                bTooClose = bTooClose || FVector2::DistanceSquared(Rock.Position, Other.Position) < Gap * Gap;
            }
            if (!bTooClose)
            {
                break;
            }
        }

        const float Distance = Rock.Position.Length();
        const float DistanceFraction = FMath::Clamp((Distance - MMiningRun::RockClearRadius) / (MMiningRun::WorldHalfSize - MMiningRun::RockClearRadius), 0.0f, 1.0f);
        const int32 Ore = BaseOre[static_cast<int32>(Rock.Size)];
        Rock.StartOre = Ore + static_cast<int32>(FMath::Floor(static_cast<float>(Ore) * 2.0f * DistanceFraction + 0.5f));
        Rock.Ore = Rock.StartOre;

        Rock.Velocity = FVector2::FromAngle(Random.FloatInRange(0.0f, 2.0f * FMath::Pi)) * Random.FloatInRange(0.0f, MMiningRun::RockMaxDrift);
        Rock.Angle = Random.FloatInRange(0.0f, 2.0f * FMath::Pi);
        Rock.SpinRate = Random.FloatInRange(-0.4f, 0.4f);
        Rock.PreviousPosition = Rock.Position;
        Rocks.Add(Rock);
    }
    return Rocks;
}

TArray<FDebris> FMiningRules::MakeDebris(MRandomStream& Random)
{
    TArray<FDebris> Debris;
    for (int32 Count = 0; Count < MMiningRun::DebrisCount; ++Count)
    {
        FDebris Piece;
        Piece.Position = RandomPointAwayFromBase(Random, MMiningRun::RockClearRadius + 300.0f);
        Piece.PreviousPosition = Piece.Position;
        Piece.Velocity = FVector2::FromAngle(Random.FloatInRange(0.0f, 2.0f * FMath::Pi)) * Random.FloatInRange(MMiningRun::DebrisMinSpeed, MMiningRun::DebrisMaxSpeed);
        Piece.Angle = Random.FloatInRange(0.0f, 2.0f * FMath::Pi);
        Piece.SpinRate = Random.FloatInRange(-3.0f, 3.0f);
        Debris.Add(Piece);
    }
    return Debris;
}

FVector2 FMiningRules::RandomPointAwayFromBase(MRandomStream& Random, float MinDistance)
{
    const float Edge = MMiningRun::WorldHalfSize - 150.0f;
    while (true)
    {
        const FVector2 Point{Random.FloatInRange(-Edge, Edge), Random.FloatInRange(-Edge, Edge)};
        if (Point.LengthSquared() >= MinDistance * MinDistance)
        {
            return Point;
        }
    }
}
