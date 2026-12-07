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
//     FVulkanMeshPass::Record(Pass, Shadows, Cull, bTwoPasses, SecondView);
class FVulkanMeshPass final
{
public: // Functions
    FVulkanMeshPass() = delete;

    /** Writes the scene's constants for the frame in flight: the view, the sun and its cascades of Shadows, the ambient
     *  light, the lights and the view mode */
    static void WriteConstants(const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows);

    /** Records the meshes into the scene light and depth images, culled with Cull; with bTwoPasses, then occlusion
     *  culling's second pass and what it found, from the draws of view SecondView */
    static void Record(const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows,
        const struct FCullConstants& Cull, bool bTwoPasses, int32 SecondView);

    /** The pipeline that draws the meshes in the view Mode */
    [[nodiscard]] static EScenePipeline GetPipeline(ESceneViewMode Mode);

private:
    /** Records one pass of the meshes, MeshPass 0 or 1, the second drawn over the first */
    static void RecordPass(const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows,
        const struct FCullConstants& Cull, int32 MeshPass, int32 SecondView);

    /** The light from all around in View, in nits: the sky's above, and below the ground's, which sends back its
     *  albedo's share of the sun's and the sky's light */
    static void MakeAmbient(const struct FSceneView& View, float (&OutSky)[4], float (&OutGround)[4]);
};
