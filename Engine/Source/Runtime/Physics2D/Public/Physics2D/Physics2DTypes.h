#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"

// Two bodies that began to touch during a step, or a body that went into a sensor
struct FContact2D final
{
    /** One of them; the sensor, when there is one */
    MEntity A;

    /** The other */
    MEntity B;

    /** Where they touch, in centimeters on the 2D plane; for a sensor, where the body is */
    FVector2 Point;

    /** The direction from A to B where they touch, of length 1, on the 2D plane */
    FVector2 Normal;
};
