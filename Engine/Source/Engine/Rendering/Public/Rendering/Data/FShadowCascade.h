#pragma once

#include "CoreMinimal.h"
#include "Math/FMatrix44.h"
#include "Math/FVector.h"

// One cascade of the sun's shadows: a box around one part of the view and its shadow map
struct FShadowCascade final
{
    /** Eye-relative world space to the cascade's clip space */
    FMatrix44 ViewProjection;

    /** The middle of its box, relative to the eye, in centimeters */
    FVector Center;

    /** Half the width of its box, in centimeters */
    float HalfWidth = 0.0f;

    /** How far along the view it reaches, in centimeters from the eye */
    float SplitDistance = 0.0f;

    /** Centimeters across one texel of its map */
    float TexelSize = 0.0f;

    /** Centimeters along the light from depth 1 to depth 0 */
    float DepthRange = 0.0f;

    /** For a cached cascade, the cell of the world its box sits in, counted along the light's axes */
    TStaticArray<int32, 3> Cell;

    /** For a cached cascade, the sun's direction it was built for: yaw and pitch in tenths of a degree */
    TStaticArray<int32, 2> LightDirection;

    /** True for the cached cascade, valid while its cell, half width and sun direction hold */
    bool bCached = false;
};
