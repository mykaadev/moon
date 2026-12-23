#pragma once

#include "CoreMinimal.h"
#include "Modules/TKeyedRegistry.h"
#include "TerrainPieces/Data/FTerrainPieceDesc.h"

// The registry of what the Terrain panel can put on a terrain; any editor module adds its own in Register
class MTerrainPieces final : public TKeyedRegistry<FTerrainPieceDesc, &FTerrainPieceDesc::Id>
{
};
