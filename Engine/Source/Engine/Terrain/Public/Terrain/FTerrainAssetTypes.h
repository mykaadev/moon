#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

class MAssetTypes;

// The asset types the terrain owns, named as asset files write them
struct FTerrainAssetTypes final
{
public: // Functions
    FTerrainAssetTypes() = delete;

    /** Registers terrain sculpts in AssetTypes */
    static void Register(MAssetTypes& AssetTypes);

public: // Variables
    /** What brushes changed on a terrain */
    static constexpr FName Sculpt = FName("TerrainSculpt");
};
