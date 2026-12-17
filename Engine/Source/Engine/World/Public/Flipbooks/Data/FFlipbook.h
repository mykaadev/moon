#pragma once

#include "Assets/FAssetId.h"
#include "Assets/FAssetsAssetTypes.h"
#include "CoreMinimal.h"

// A flipbook, as a .flipbook file holds it in its [Flipbook] table: frames of the same size on
// a sprite sheet, a texture with many pictures in a grid, read left to right and top to bottom,
// shown one after another at a rate
//
//     [Flipbook]
//     Texture = "<the sheet's id>"
//     FrameSize = [64, 64]
//     Columns = 4
//     FrameCount = 4
//     FramesPerSecond = 12.0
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
