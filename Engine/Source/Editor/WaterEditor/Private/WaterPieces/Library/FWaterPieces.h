#pragma once

#include "CoreMinimal.h"
#include "TerrainPieces/Data/FTerrainSpot.h"

// The water that the Terrain panel puts on a terrain, each with the modifier that digs its bed
class FWaterPieces final
{
public: // Functions
    FWaterPieces() = delete;

    /** Adds the pieces to Pieces */
    static void RegisterPieces(class MTerrainPieces& Pieces);

private: // Functions
    /** Makes Entity a lake inside its spline */
    static void FillLake(MEntity Entity, const FTerrainSpot& Spot);

    /** Makes Entity a river along its spline */
    static void FillRiver(MEntity Entity, const FTerrainSpot& Spot);

    /** Makes Entity water as far as the eye reaches, at the height of Spot */
    static void FillOcean(MEntity Entity, const FTerrainSpot& Spot);

    /** Makes Entity a waterfall down to the ground in front of Spot */
    static void FillWaterfall(MEntity Entity, const FTerrainSpot& Spot);
};
