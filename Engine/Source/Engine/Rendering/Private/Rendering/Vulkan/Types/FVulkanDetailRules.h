#pragma once

#include "Core/CoreMinimal.h"

#include <volk.h>

// The detail rules of one view in GPU memory
struct FVulkanDetailRules final
{
    /** Where it is what each kind of thing gets, as FGpuDetailRule by the number of its rules */
    VkDeviceAddress Address = 0;

    /** The least size of what the view shows, among all kinds, in pixels */
    float LeastSize = 0.0f;
};
