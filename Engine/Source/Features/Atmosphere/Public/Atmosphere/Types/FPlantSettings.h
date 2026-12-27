#pragma once

#include "Core/CoreMinimal.h"

// How the plants of one scene give way
struct MSTRUCT(DisplayName("Plants"), Tooltip("How plants give way to what has a Plant Pusher")) FPlantSettings final
{
    /** How far from the camera plants give way, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(400.0f), ClampMax(6400.0f), Units("cm"),
        Tooltip("How far from the camera plants give way. A camera that looks from high above needs more, which costs more"))
    float GiveWayWithin = 1600.0f;
};
