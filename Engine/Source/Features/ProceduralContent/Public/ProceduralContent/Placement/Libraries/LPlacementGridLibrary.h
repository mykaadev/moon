#pragma once

#include "Core/CoreMinimal.h"
#include "ProceduralContent/Placement/Types/PlacementTypes.h"

// Starts of sparse things, such as villages, dungeons or camps, one chance in each square of a grid of Spacing. A
// square's start depends only on the seed and the square, so a finite world asks for all of them and an endless world
// asks only near the player, and both get the same starts
class LPlacementGridLibrary final
{
public: // Functions
    LPlacementGridLibrary() = delete;

    /** The start of Cell, or nothing when the square has none */
    [[nodiscard]] static TOptional<FPlacementSite> GetSite(const FPlacementGridSettings& Settings, uint64 Seed, FRegion Cell);

    /** The starts between Min and Max, row by row */
    [[nodiscard]] static TArray<FPlacementSite> FindSites(const FPlacementGridSettings& Settings, uint64 Seed, FVector2 Min, FVector2 Max);
};
