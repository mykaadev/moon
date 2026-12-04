#pragma once

#include "CoreMinimal.h"
#include "Math/FMatrix44.h"
#include "Math/FVector.h"

// One cascade of the sun's shadows: a box along the sun's light around one part of the view,
// relative to the eye, and the shadow map that sees it. The farthest cascade of a view with
// perspective is cached: its box sits still in the world while the eye moves inside one cell, so
// its map can be drawn once and used for several frames
struct FShadowCascade final
{
    /** Eye-relative world space to the cascade's clip space: X and Y across its map, depth 1 nearest the sun */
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

    /** A caster whose bounding sphere has a smaller radius, in centimeters, covers less than a texel and is not drawn */
    float MinCasterRadius = 0.0f;

    /** For a cached cascade, the cell of the world its box sits in, counted along the light's axes */
    int32 Cell[3] = {};

    /** For a cached cascade, the bits of its half width, which change with the view's lens and shadow settings */
    uint32 HalfWidthBits = 0;

    /** For a cached cascade, the sun's direction it was built for: yaw and pitch in tenths of a degree */
    int32 LightDirection[2] = {};

    /** True for the cached cascade: its map stays valid while the cell, the half width and the sun's direction stay the same */
    bool bCached = false;
};
