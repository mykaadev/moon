#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// A set whose pictures are shown in place of those of the Animator's own set
struct MSTRUCT(DisplayName("Skin")) FAnimatorSkin final
{
    /** The layer that it dresses; empty for all */
    MPROPERTY(EditAnywhere, Options("AnimationLayers"), Tooltip("The layer that it dresses. Empty for all"))
    FString Layer;

    MPROPERTY(EditAnywhere, AssetType("AnimationSet"))
    FAssetId Set;
};
