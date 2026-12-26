#pragma once

#include "Core/CoreMinimal.h"
#include "ProceduralContent/Placement/Types/PlacementTypes.h"

// A grid of square regions over the world, each Size centimeters wide, the region (0, 0) starting at the origin. A
// world made region by region is the same in any order, which a finite world uses to spread the work and an endless
// one uses to make only what is near
class LRegionsLibrary final
{
public: // Functions
    LRegionsLibrary() = delete;

    /** The region that Location is in */
    [[nodiscard]] static FRegion GetRegion(FVector2 Location, float Size);

    /** The corner of Region nearest the origin's corner, its lowest X and Y */
    [[nodiscard]] static FVector2 GetMin(FRegion Region, float Size);

    /** The middle of Region */
    [[nodiscard]] static FVector2 GetCenter(FRegion Region, float Size);

    /** The regions that touch the rectangle from Min to Max, row by row */
    [[nodiscard]] static TArray<FRegion> GetRegionsInBox(FVector2 Min, FVector2 Max, float Size);

    /** The regions that touch the circle of Radius around Center, the nearest first */
    [[nodiscard]] static TArray<FRegion> GetRegionsInRadius(FVector2 Center, float Radius, float Size);

    /** A seed of Region's own, from the world's Seed */
    [[nodiscard]] static uint64 GetSeed(uint64 Seed, FRegion Region);
};
