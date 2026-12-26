#pragma once

#include "Core/CoreMinimal.h"

// Makes plants lean away from the entity, and come back once it is gone
struct MSTRUCT(DisplayName("Plant Pusher"), Tooltip("Pushes grass and bushes aside, for a character, an animal or a wheel. It moves every mesh whose material has a Bend")) CPlantPusherComponent final
{
    /** How far it reaches, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How far around the entity plants lean away from it"))
    float Radius = 70.0f;
};
