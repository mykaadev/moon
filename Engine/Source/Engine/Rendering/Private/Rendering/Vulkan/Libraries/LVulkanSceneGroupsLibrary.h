#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

// The test of a scene's groups on the GPU, which starts the test of the members of those that a view may show
class LVulkanSceneGroupsLibrary final
{
public: // Functions
    LVulkanSceneGroupsLibrary() = delete;

    /** Makes the frame's buffers ready; gives where FGroupWork is */
    [[nodiscard]] static VkDeviceAddress Prepare(FVulkanScenePass& Pass);

    /** Gives Constants the group of each section when the view shows the scene's groups */
    static void WriteConstants(FVulkanScenePass& Pass, FSceneConstants& Constants);

    /** Finds the groups that the culling pass of Cull may show: for the camera, and in the first pass for the shadow pages too */
    static void Record(FVulkanScenePass& Pass, const FCullConstants& Cull);

    /** Tests the members of the groups found for the camera, with the pipeline that is bound */
    static void DispatchCamera(FVulkanScenePass& Pass);

    /** Tests the members of the groups found for the shadow pages, with the pipeline that is bound */
    static void DispatchShadows(FVulkanScenePass& Pass);
};
