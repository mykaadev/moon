#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"
#include "TerrainPieces/Data/FTerrainSpot.h"

// Something that is put on a terrain with a click in the viewport, such as a hill, a road or a river
struct FTerrainPieceDesc final
{
    /** Its id, which terrain.add takes, such as "Road" */
    FName Id;

    /** The heading it is listed under, such as "Shape" or "Water" */
    FString Group;

    /** What people read, and what its entity is called */
    FString Name;

    /** What it does, in a sentence */
    FString Description;

    /** The lines of its icon, as FUIDrawings reads them */
    FString Drawing;

    /** How wide its spline begins, in centimeters; 0 for a piece without a spline */
    float Width = 0.0f;

    /** True when its spline goes around something, such as a lake */
    bool bClosed = false;

    /** True when the entity turns its X down the slope, such as for a waterfall */
    bool bFacesDownhill = false;

    /** Gives Entity, new and in place at Spot, the components that make it */
    TFunction<void(MEntity Entity, const FTerrainSpot& Spot)> Fill{};
};
