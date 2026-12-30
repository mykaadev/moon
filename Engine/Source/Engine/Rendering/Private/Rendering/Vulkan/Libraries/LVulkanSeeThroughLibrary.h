#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// Water and glass, drawn after everything solid over a copy of its light and depth
class LVulkanSeeThroughLibrary final
{
public: // Functions
    LVulkanSeeThroughLibrary() = delete;

    /** Finds the water and the glass of Instances that this view sees and draws as such, and makes the images they read */
    static void Plan(FVulkanScenePass& Pass, MInstanceScene& Instances);

    /** Writes what they read into Constants */
    static void WriteConstants(const FVulkanScenePass& Pass, struct FSceneConstants& Constants);

    /** Draws the water into the light and the depth, so the air in front of it is worked out for its surface, over the glass behind it */
    static void RecordWater(FVulkanScenePass& Pass, const struct FCullConstants& Cull);

    /** Draws the glass over the light, once that has its air */
    static void RecordGlass(FVulkanScenePass& Pass, const struct FCullConstants& Cull);

private:
    /** Copies the light, and with bDepth the depth, as they are before the water */
    static void CopyBehind(FVulkanScenePass& Pass, bool bDepth);

    /** Draws the glass that lies behind water, before that, and copies the light again so that the water shows it */
    static void RecordBehindWater(FVulkanScenePass& Pass, const struct FCullConstants& Cull);

    /** Draws the batches of water with Pipeline, which is bound to nothing yet, in the rendering that has begun */
    static void DrawWater(FVulkanScenePass& Pass, EScenePipeline Pipeline);

    /** Draws the batches of Pipeline over what is there, glass from far to near and with bBehindWater only where water
     * lies in front of it */
    static void Record(FVulkanScenePass& Pass, const struct FCullConstants& Cull, EScenePipeline Pipeline, bool bBehindWater = false);
};
