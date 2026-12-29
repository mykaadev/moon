#pragma once

#include "Core/CoreMinimal.h"

// How the wind of one scene meets what stands in it
struct MSTRUCT(DisplayName("Wind"), Tooltip("How the wind meets what stands in it")) FWindSettings final
{
    /** True when the wind goes around colliders near the camera: calm behind a wall, faster beside it */
    MPROPERTY(EditAnywhere, Tooltip("Near the camera, the wind goes around what has a collider: it is calm behind a wall and faster beside it. Turn it off to let the wind blow through everything, which costs less"))
    bool bFlowsAroundObstacles = true;
};
