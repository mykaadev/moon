#pragma once

#include "CoreMinimal.h"
#include "Terrain/TerrainTypes.h"
#include "World/MEntity.h"

// Questions about areas on the ground, in the flat space of the entity they are gathered for:
// which areas there are, how far a point lies from one, and how much scatter they leave there
//
//     const TArray<FAreaCapsule> Clear = FAreas::Gather(Terrain, EAreaUse::Clear);
//     const float Left = FAreas::GetDensityFactor(Clear, {1200.0f, -300.0f});
class FAreas final
{
public: // Functions
    FAreas() = delete;

    /** The active areas of Use, as capsules on the X and Y axes of Space's entity: Clear areas from all of its world, Hole areas only from Space's own children */
    [[nodiscard]] static TArray<FAreaCapsule> Gather(MEntity Space, EAreaUse Use);

    /** How far Point lies outside Area, in centimeters; below 0 inside it */
    [[nodiscard]] static float SignedDistance(const FAreaCapsule& Area, FVector2 Point);

    /** How much of a scatter's density Areas leave at Point: 0 inside any of them, rising to 1 over each one's Falloff, multiplied together */
    [[nodiscard]] static float GetDensityFactor(TArrayView<const FAreaCapsule> Areas, FVector2 Point);

    /** The closed outline of Area grown by Grow centimeters, as points no more than Spacing apart, going around once; the first point is not repeated */
    [[nodiscard]] static TArray<FVector2> GetOutline(const FAreaCapsule& Area, float Grow, float Spacing);

private:
    /** Area of Entity as a capsule in the space of the world transform Space */
    [[nodiscard]] static FAreaCapsule MakeCapsule(MEntity Entity, const struct FAreaComponent& Area, const FTransform& Space);
};
