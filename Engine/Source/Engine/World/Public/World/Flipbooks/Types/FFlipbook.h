#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"
#include "World/Flipbooks/Types/FlipbooksTypes.h"

// One frame of a flipbook
struct MSTRUCT(DisplayName("Frame")) FFlipbookFrame final
{
    /** The piece of the texture that it shows, by name */
    MPROPERTY(EditAnywhere)
    FString Piece;

    /** How long it shows, in frames of the flipbook's rate */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Tooltip("How many frames it shows for: 2 is twice as long"))
    int32 Length = 1;

    /** What gameplay hears when it starts, such as Footstep; empty for nothing */
    MPROPERTY(EditAnywhere, Tooltip("What gameplay hears when this frame starts, such as Footstep"))
    FString Event;
};

// A flipbook as a .flipbook file holds it: pieces of a texture that show in turn
struct FFlipbook final
{
    /** The texture, cut into pieces */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture), Tooltip("A texture that is cut into pieces"))
    FAssetId Texture;

    /** How fast it plays */
    MPROPERTY(EditAnywhere, ClampMin(0.1f))
    float FramesPerSecond = 12.0f;

    /** In which order the frames show */
    MPROPERTY(EditAnywhere)
    EFlipbookPlay Play = EFlipbookPlay::Forward;

    /** True to start again after the last frame; false to stay on it */
    MPROPERTY(EditAnywhere)
    bool bLoop = true;

    /** The frames */
    MPROPERTY()
    TArray<FFlipbookFrame> Frames;
};
