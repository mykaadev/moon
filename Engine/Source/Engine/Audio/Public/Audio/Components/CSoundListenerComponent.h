#pragma once

#include "Core/CoreMinimal.h"

// The ears of the player. Without one, the camera hears
struct MSTRUCT(DisplayName("Sound Listener"), Tooltip("The player hears from here and not from the camera, such as with a camera high above the character")) CSoundListenerComponent final
{
    /** True to hear as if the ears faced where the camera looks */
    MPROPERTY(EditAnywhere, Tooltip("Left and right are those of the picture, wherever the entity faces"))
    bool bFacesLikeCamera = true;

    /** Where the ears are from the entity, in centimeters */
    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("Such as the head of a character whose place is at its feet"))
    FVector Offset;
};
