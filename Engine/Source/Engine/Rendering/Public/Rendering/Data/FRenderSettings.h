#pragma once

#include "CoreMinimal.h"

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

    /** True when the pages of the sun's shadow map are kept over frames */
    MPROPERTY(Setting, Tooltip("Keep the pages of the sun's shadow map over frames, drawing again only where casters changed"))
    bool bShadowCache = true;

    /** True when the camera skips meshes hidden behind others */
    MPROPERTY(Setting, Tooltip("Skip meshes hidden behind what the camera saw last frame, tested against a depth pyramid in a second culling pass"))
    bool bOcclusionCulling = true;

    /** True when meshes that were cut into clusters draw only the clusters in sight */
    MPROPERTY(Setting, Tooltip("Draw only the clusters in sight of the meshes that have Selene on; false draws those meshes whole"))
    bool bSelene = true;

    /** The most clusters that one view has room for, its shadows included; meshes past it draw whole */
    MPROPERTY(Setting, Tooltip("The most clusters that one view has room for, its shadows included. Meshes that do not fit draw whole. 1048576 take up to 24 MB of GPU memory"))
    int32 MostClusters = 1048576;

    /** The most pixels a simpler level of detail may stray from the full mesh on screen */
    MPROPERTY(Setting, Tooltip("The most pixels a simpler level of detail may stray from the full mesh on screen; 0 draws only full meshes"))
    float LodError = 1.0f;

    /** True when each pixel's light is worked out once, after all meshes are drawn */
    MPROPERTY(Setting, Tooltip("Draw which triangle each pixel shows first, then work out each pixel's light once; false lights every triangle as it is drawn"))
    bool bVisibilityBuffer = true;

    /** True when the edges of 3D views with perspective are smoothed over frames */
    MPROPERTY(Setting, Tooltip("Smooth the edges of 3D views with perspective, by blending each frame into the ones before"))
    bool bAntiAliasing = true;

    /** True to draw the clouds with fewer steps */
    MPROPERTY(Setting, Tooltip("Draw the clouds with fewer steps, for slower computers. Their edges look rougher"))
    bool bFastClouds = false;
};
