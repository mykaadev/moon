#pragma once

#include "Core/CoreMinimal.h"

// The renderer's settings, such as r.VSync, read as it starts and after each change
struct FRenderSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "r";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Rendering";

    /** The full name of bVSync's setting, for the command line */
    static constexpr FStringView VSyncName = "r.VSync";

    /** True when frames wait for the display */
    MPROPERTY(Setting, Tooltip("Wait for the display between frames"))
    bool bVSync = true;

    /** The most frames in a second; 0 for as many as there can be */
    MPROPERTY(Setting, ClampMin(0), Tooltip("The most frames in a second, to save power and heat. 0 is no limit"))
    int32 MaxFrameRate = 0;

    /** True when the pages of the sun's shadow map are kept over frames */
    MPROPERTY(Setting, Advanced, Tooltip("Keep the pages of the sun's shadow map over frames, drawing again only where casters changed"))
    bool bShadowCache = true;

    /** True when the camera skips meshes hidden behind others */
    MPROPERTY(Setting, Advanced, Tooltip("Skip meshes hidden behind what the camera saw last frame, tested against a depth pyramid in a second culling pass"))
    bool bOcclusionCulling = true;

    /** The most clusters that one view makes room for, its shadows included; meshes past it draw whole */
    MPROPERTY(Setting, Advanced, ClampMin(0), Tooltip("The most clusters that one view makes room for, its shadows included. The room grows with what the scene needs, up to a quarter of the free GPU memory. Meshes that do not fit draw whole. A million clusters take up to 60 MB"))
    int32 MostClusters = 16777216;

    /** The most pixels that what is drawn may stray from the full mesh */
    MPROPERTY(Setting, ClampMin(0.0f), Units("px"), Tooltip("The most pixels that a mesh may stray from its full detail on screen; 0 draws every triangle"))
    float DetailError = 1.0f;

    /** True when each pixel's light is worked out once, after all meshes are drawn */
    MPROPERTY(Setting, Advanced, Tooltip("Draw which triangle each pixel shows first, then work out each pixel's light once; false lights every triangle as it is drawn"))
    bool bVisibilityBuffer = true;

    /** True when the edges of 3D views with perspective are smoothed over frames */
    MPROPERTY(Setting, Tooltip("Smooth the edges of 3D views with perspective, by blending each frame into the ones before"))
    bool bAntiAliasing = true;

    /** True to draw the clouds with fewer steps */
    MPROPERTY(Setting, Tooltip("Draw the clouds with fewer steps, for slower computers. Their edges look rougher"))
    bool bFastClouds = false;
};
