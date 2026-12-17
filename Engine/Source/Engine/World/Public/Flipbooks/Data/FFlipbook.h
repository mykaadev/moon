#pragma once

#include "Assets/FAssetId.h"
#include "Assets/FAssetsAssetTypes.h"
#include "CoreMinimal.h"

// A flipbook as a .flipbook file holds it: equal frames on a sprite sheet
struct FFlipbook final
{
    /** The sprite sheet */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Texture;

    /** The size of each frame on the sheet, in pixels */
    MPROPERTY(EditAnywhere, ClampMin(1.0f))
    FVector2 FrameSize = FVector2(64.0f, 64.0f);

    /** The frames in each row of the sheet */
    MPROPERTY(EditAnywhere, ClampMin(1.0f))
    int32 Columns = 1;

    /** The sheet's frame that the flipbook starts with, counted from 0 */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    int32 FirstFrame = 0;

    /** How many frames it shows */
    MPROPERTY(EditAnywhere, ClampMin(1.0f))
    int32 FrameCount = 1;

    /** How fast it plays */
    MPROPERTY(EditAnywhere, ClampMin(0.1f))
    float FramesPerSecond = 12.0f;

    /** True to start again after the last frame; false to stay on it */
    MPROPERTY(EditAnywhere)
    bool bLoop = true;
};
