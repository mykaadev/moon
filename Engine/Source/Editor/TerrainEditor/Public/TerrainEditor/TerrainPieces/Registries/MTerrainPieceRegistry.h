#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "TerrainEditor/TerrainPieces/Types/FTerrainPieceDesc.h"

// The registry of what the Terrain panel can put on a terrain; any editor module adds its own in Register
class MTerrainPieceRegistry final : public TKeyedRegistry<FTerrainPieceDesc, &FTerrainPieceDesc::Id>
{
};
