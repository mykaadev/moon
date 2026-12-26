#pragma once

#include "Core/CoreMinimal.h"

// Marks a sprite as a layer of the Animator of its parent
struct MSTRUCT(DisplayName("Animation Layer")) CAnimationLayerComponent final
{
    /** The layer of the set that it shows */
    MPROPERTY(EditAnywhere, Options("AnimationLayers"), Tooltip("The layer of the set that it shows, such as Weapon"))
    FString Layer;
};
