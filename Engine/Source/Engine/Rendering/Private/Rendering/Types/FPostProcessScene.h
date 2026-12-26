#pragma once

#include "Core/CoreMinimal.h"

// A view's depth image and what turns it into places, as PostProcess.slang reads it.
// It is written only for views with a running post process that reads depth
struct FPostProcessScene final
{
    /** Where the middle of the picture looks, and the depth image's texture index */
    FVector Forward;
    uint32 Depth = 0;

    /** The ways from the picture's middle to its right and top edge, a centimeter in front of the eye */
    FVector Right;

    /** How far the near plane is from the eye, in centimeters */
    float NearClip = 0.0f;
    FVector Up;

    /** For a view without perspective, half of how deep it reaches; else 0 */
    float OrthographicDepth = 0.0f;

    /** Where the eye is in the world */
    FVector Eye;
    uint32 Unused = 0;

    /** The depth image's size, in pixels, and how far it is drawn aside, as a share of its size */
    FVector2 DepthSize;
    FVector2 Shift;
};
