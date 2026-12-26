#pragma once

#include "Core/CoreMinimal.h"

// Where a view looks from, to tell how large a character is in it
struct FPoseEye final
{
    /** Where it is */
    FVector Place;

    /** How many of the picture's pixels a centimeter takes: at 1 cm from the eye with perspective, else anywhere */
    float PixelsPerCentimeter = 0.0f;

    /** True when what is farther away looks smaller */
    bool bPerspective = true;
};
