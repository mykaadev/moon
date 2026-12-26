#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"

// What new shapes are made with
struct MSTRUCT() FBlockoutSettings final
{
    /** The material of new shapes */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Material), Tooltip("The material of new shapes, and what Set Material gives to faces"))
    FAssetId Material;

    /** The size of the grid that places keep to */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("Places and heights keep to this grid. 0 for no grid; Ctrl leaves it while you draw"))
    float Grid = 50.0f;
};
