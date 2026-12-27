#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

// The map around a view of what is pushed aside, kept from frame to frame
struct FVulkanPushMap final
{
    /** The map of the last frame that made one, and the one before it */
    TUniquePtr<FVulkanBuffer> Maps[2];

    /** The first cell of each, along X and Y */
    int32 First[2][2] = {};

    /** How many cells they have along each side, and how large one is, in centimeters */
    int32 Cells = 0;
    float CellSize = 1.0f;

    /** Which of the two is the last */
    int32 Current = 0;

    /** How many of the two hold something, the last first */
    int32 Held = 0;

    /** How long ago something pushed, in seconds */
    float Quiet = 0.0f;
};
