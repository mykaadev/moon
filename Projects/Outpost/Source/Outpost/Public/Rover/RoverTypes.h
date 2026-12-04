#pragma once

#include "CoreMinimal.h"

// What the rover is asked to do during one step
struct FRoverControls final
{
    /** Drive from -1 to 1: forward pushes the motors, backward brakes and then reverses */
    MPROPERTY(VisibleAnywhere)
    float Throttle = 0.0f;

    /** Steering from -1, full left, to 1, full right */
    MPROPERTY(VisibleAnywhere)
    float Steer = 0.0f;

    /** True while the handbrake holds every wheel */
    MPROPERTY(VisibleAnywhere)
    bool bHandbrake = false;
};
