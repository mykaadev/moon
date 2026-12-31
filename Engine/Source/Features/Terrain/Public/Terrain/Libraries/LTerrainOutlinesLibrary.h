#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// The lines around what works on a terrain: its modifiers and its volumes
class LTerrainOutlinesLibrary final
{
public: // Functions
    LTerrainOutlinesLibrary() = delete;

    /** The terrain that Entity is, or is a child of at any depth; not valid without one */
    [[nodiscard]] static FEntity FindTerrain(FEntity Entity);

    /** The lines around the modifier or volume Entity in the world, each a list of points. Empty for all others, and before the ground of its
     * terrain is made */
    [[nodiscard]] static TArray<TArray<FVector>> GetOutlines(FEntity Entity);
};
