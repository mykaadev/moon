#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// The meshes lit in physical units into the view's scene light image, with depth
class LVulkanMeshPassLibrary final
{
public: // Functions
    LVulkanMeshPassLibrary() = delete;

    /** Writes the scene's constants for the frame in flight */
    static void WriteConstants(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows);

    /** Records the meshes into the scene light and depth images, culled with Cull */
    static void Record(FVulkanScenePass& Pass, const struct FCullConstants& Cull);

    /** The pipeline that draws the meshes in the view Mode */
    [[nodiscard]] static EScenePipeline GetPipeline(EViewSurfaces Surfaces);

    /** What the shaders of the meshes get while they draw for Pass, culled with Cull */
    [[nodiscard]] static struct FMeshConstants MakeConstants(const FVulkanScenePass& Pass, const struct FCullConstants& Cull);

    /** Adds to Accesses, of which there are Count, what drawing the meshes reads */
    static void AddDrawAccesses(const FVulkanScenePass& Pass, TArrayView<struct FGpuAccess> Accesses, int32& Count);

private:
    /** Draws the sky and the stars where no mesh is */
    static void RecordSky(FVulkanScenePass& Pass);

    /** Records one pass of the meshes, MeshPass 0 or 1, the second drawn over the first */
    static void RecordPass(FVulkanScenePass& Pass, const struct FCullConstants& Cull, int32 MeshPass);
};
