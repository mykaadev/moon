#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// The meshes lit in physical units into the view's image of scene light, with depth: the sun with
// its cascaded shadows, the point and spot lights, and the light from all around. With occlusion
// culling they are drawn in two passes, the second over the first
//
//     FVulkanMeshPass::WriteConstants(Pass, Shadows);
//     FVulkanMeshPass::Record(Pass, Shadows, Cull);
class FVulkanMeshPass final
{
public: // Functions
    FVulkanMeshPass() = delete;

    /** Writes the scene's constants for the frame in flight: the view, the sun and its cascades of Shadows, the ambient
     *  light, the lights and the view mode */
    static void WriteConstants(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows);

    /** Records the meshes into the scene light and depth images, culled with Cull; when the pass draws in two, then
     *  occlusion culling's second pass and what it found */
    static void Record(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, const struct FCullConstants& Cull);

    /** The pipeline that draws the meshes in the view Mode */
    [[nodiscard]] static EScenePipeline GetPipeline(ESceneViewMode Mode);

private:
    /** Records one pass of the meshes, MeshPass 0 or 1, the second drawn over the first */
    static void RecordPass(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows,
        const struct FCullConstants& Cull, int32 MeshPass);
};
