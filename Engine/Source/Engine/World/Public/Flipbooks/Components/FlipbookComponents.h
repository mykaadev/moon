#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "World/FWorldAssetTypes.h"

// Plays a flipbook on the entity's sprite: each frame, the sprite takes the flipbook's sheet
// and the region of the frame due
struct MSTRUCT(DisplayName("Flipbook")) FFlipbookComponent final
{
    /** The .flipbook asset */
    MPROPERTY(EditAnywhere, AssetType(FWorldAssetTypes::Flipbook))
    FAssetId Flipbook{};

    /** How fast it plays: 1 at the flipbook's own rate, 2 twice as fast */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Speed = 1.0f;

    /** False to hold the frame it is on */
    MPROPERTY(EditAnywhere)
    bool bPlaying = true;

    /** Seconds it has played */
    MPROPERTY(Transient)
    float Time = 0.0f;
};
