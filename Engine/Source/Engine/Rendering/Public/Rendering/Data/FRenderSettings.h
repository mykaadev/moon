#pragma once

#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"

// The renderer's settings, such as r.VSync. The renderer reads them as it starts and after
// each change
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

    /** True when the farthest shadow cascade may be kept over frames */
    MPROPERTY(Setting, Tooltip("Keep the farthest shadow cascade over frames, drawing again only where its casters changed"))
    bool bShadowCache = true;

    /** True when the camera skips meshes hidden behind others */
    MPROPERTY(Setting, Tooltip("Skip meshes hidden behind what the camera saw last frame, tested against a depth pyramid in a second culling pass"))
    bool bOcclusionCulling = true;

    /** The most pixels a simpler level of detail may stray from the full mesh on screen */
    MPROPERTY(Setting, Tooltip("The most pixels a simpler level of detail may stray from the full mesh on screen; 0 draws only full meshes"))
    float LodError = 1.0f;

    /** True to draw the clouds with fewer steps */
    MPROPERTY(Setting, Tooltip("Draw the clouds with fewer steps, for slower computers. Their edges look rougher"))
    bool bFastClouds = false;
};
