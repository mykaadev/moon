#pragma once

#include "Core/CoreMinimal.h"

// A place on a spline
struct FSplinePlace final
{
    /** Where it is */
    FVector Location;

    /** The way the spline goes there, of length 1 */
    FVector Direction = FVector::Forward();

    /** How wide the spline is there, in centimeters */
    float Width = 0.0f;

    /** How far it is from the start, along the spline, in centimeters */
    float Along = 0.0f;

    /** The place as a number of points: 2.5 lies between the points 2 and 3 */
    float Point = 0.0f;
};
