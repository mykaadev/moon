#pragma once

#include "CoreMinimal.h"
#include "Terrain/TerrainTypes.h"
#include "World/MEntity.h"

// Questions about the areas that cut holes in a terrain
class FAreas final
{
public: // Functions
    FAreas() = delete;

    /** Registers the areas overlay in Categories */
    static void RegisterCategory(class MDebugCategories& Categories);

    /** The active areas among Terrain's own children, as capsules on the X and Y axes of Terrain */
    [[nodiscard]] static TArray<FAreaCapsule> GatherHoles(MEntity Terrain);

    /** How far Point lies outside Area, in centimeters; below 0 inside it */
    [[nodiscard]] static float SignedDistance(const FAreaCapsule& Area, FVector2 Point);

    /** The closed outline of Area as points at most Spacing apart */
    [[nodiscard]] static TArray<FVector2> GetOutline(const FAreaCapsule& Area, float Spacing);

public: // Variables
    /** The overlay that outlines the areas */
    static constexpr FStringView Category = "areas";

    /** The color of the areas overlay */
    static constexpr FColor Color = FColor::FromHex(0xEE5A5A);

private:
    /** Area of Entity as a capsule in the space of the world transform Space */
    [[nodiscard]] static FAreaCapsule MakeCapsule(
        MEntity Entity, const struct FAreaComponent& Area, const FTransform& Space);
};
