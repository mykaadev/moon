#pragma once

#include "Core/CoreMinimal.h"

// One level of the pages of the sun's shadow map: a square of pages around the eye, twice as wide as the level before
struct FShadowPageLevel final
{
    /** Where the eye lies inside its page, from 0 to 1 */
    FVector2 EyePlace;

    /** The page the eye is in, counted from the world's origin */
    int32 EyeColumn = 0;
    int32 EyeRow = 0;

    /** Centimeters across one texel, and across the inside of one page */
    float TexelSize = 0.0f;
    float PageSize = 0.0f;
};
