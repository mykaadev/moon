#pragma once

#include "CoreMinimal.h"
#include "Run/RunTypes.h"

// Where the run's entities are on its 2D plane, and how a new run's field is made
class FMiningRules final
{
public: // Functions
    FMiningRules() = delete;

    /** Where Entity is on the run's 2D plane, in centimeters */
    [[nodiscard]] static FVector2 GetPosition(MEntity Entity);

    /** Where Entity was at the previous step, for smooth drawing */
    [[nodiscard]] static FVector2 GetPreviousPosition(MEntity Entity);

    /** Which way Entity faces on the 2D plane, in radians */
    [[nodiscard]] static float GetAngle(MEntity Entity);

    /** Moves Entity to Position on the 2D plane at once; the physics takes it from there */
    static void SetPosition(MEntity Entity, FVector2 Position);

    /** A transform at a 2D position on Plane, facing a 2D angle */
    [[nodiscard]] static FTransform MakeTransform(const struct FScenePlane& Plane, FVector2 Position, float Angle);

    /** The rocks of a new run as Settings ask, in order, from Random. Radii and BaseOre give each size's radius and ore, smallest first */
    [[nodiscard]] static TArray<FOreRock> MakeRocks(MRandomStream& Random, const struct FMiningRunSettings& Settings, const float (&Radii)[RockSizeCount], const int32 (&BaseOre)[RockSizeCount]);

    /** The debris of a new run as Settings ask, in order, from Random */
    [[nodiscard]] static TArray<FDebris> MakeDebris(MRandomStream& Random, const struct FMiningRunSettings& Settings);

private:
    /** A random point at least MinDistance from the base and away from the edge of a world of HalfSize */
    [[nodiscard]] static FVector2 RandomPointAwayFromBase(MRandomStream& Random, float HalfSize, float MinDistance);
};
