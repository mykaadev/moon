#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// Water and glass, drawn after everything solid over a copy of its light and depth
class FVulkanSeeThrough final
{
public: // Functions
    FVulkanSeeThrough() = delete;

    /** Finds whether Instances has water and glass that this view draws as such, and makes the images they read */
    static void Plan(FVulkanScenePass& Pass, const MInstanceScene& Instances);

    /** Writes what they read into Constants */
    static void WriteConstants(const FVulkanScenePass& Pass, struct FSceneConstants& Constants);

    /** Draws the water into the light and the depth, so the air in front of it is worked out for its surface */
    static void RecordWater(FVulkanScenePass& Pass, const struct FCullConstants& Cull);

    /** Draws the glass over the light, once that has its air */
    static void RecordGlass(FVulkanScenePass& Pass, const struct FCullConstants& Cull);

private:
    /** Copies the light and the depth, as they are before the water */
    static void CopyBehind(FVulkanScenePass& Pass);

    /** Draws the batches of Pipeline over what is there */
    static void Record(FVulkanScenePass& Pass, const struct FCullConstants& Cull, EScenePipeline Pipeline);
};
