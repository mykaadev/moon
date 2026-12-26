#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

class MAssetTypeRegistry;

// The asset types the terrain owns, named as asset files write them
struct FTerrainAssetTypes final
{
public: // Functions
    FTerrainAssetTypes() = delete;

    /** Registers terrain sculpts in AssetTypes */
    static void Register(MAssetTypeRegistry& AssetTypes);

public: // Variables
    /** What brushes changed on a terrain */
    static constexpr FName Sculpt = FName("TerrainSculpt");
};
