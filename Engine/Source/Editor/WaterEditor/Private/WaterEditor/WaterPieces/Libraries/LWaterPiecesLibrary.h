#pragma once

#include "Core/CoreMinimal.h"
#include "TerrainEditor/TerrainPieces/Types/FTerrainSpot.h"

// The water that the Terrain panel puts on a terrain, each with the modifier that digs its bed
class LWaterPiecesLibrary final
{
public: // Functions
    LWaterPiecesLibrary() = delete;

    /** Adds the pieces to Pieces */
    static void RegisterPieces(class MTerrainPieceRegistry& Pieces);

private: // Functions
    /** Makes Entity a lake inside its spline */
    static void FillLake(FEntity Entity, const FTerrainSpot& Spot);

    /** Makes Entity a river along its spline */
    static void FillRiver(FEntity Entity, const FTerrainSpot& Spot);

    /** Makes Entity water as far as the eye reaches, at the height of Spot */
    static void FillOcean(FEntity Entity, const FTerrainSpot& Spot);

    /** Makes Entity a waterfall down to the ground in front of Spot */
    static void FillWaterfall(FEntity Entity, const FTerrainSpot& Spot);
};
