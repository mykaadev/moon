#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Objects/MInstanceScene.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// The draws and dispatches of a 3D scene's passes, and the indirect draws of placed meshes
class LVulkanSceneDrawsLibrary final
{
public: // Functions
    LVulkanSceneDrawsLibrary() = delete;

    /** Writes one set of draws per view, plans the room for clusters, and gives the batches in drawing order */
    [[nodiscard]] static TArray<MInstanceScene::FBatch> WriteDraws(
        FVulkanScenePass& Pass, MInstanceScene& Instances, int32 ViewCount, bool bSecondCamera);

    /** Records one view's draws from FirstCommand with Pipeline: one call per run of batches, one more for clusters */
    static void DrawBatches(FVulkanScenePass& Pass, int32 FirstCommand, EScenePipeline Pipeline);

    /** Limits drawing to the scene's part of the target; gives that part's size, at least one pixel */
    static FVector2 SetSceneViewport(FVulkanScenePass& Pass);

    /** Records one draw of Pipeline with Constants; by default one triangle covers the picture */
    template <typename ConstantsType>
    static void Draw(FVulkanScenePass& Pass, EScenePipeline Pipeline, const ConstantsType& Constants,
        uint32 Corners = 3, uint32 Instances = 1)
    {
        Pass.Bind(Pipeline);
        Pass.Pipelines->PushConstants(Pass.Commands, Constants);
        DrawBound(Pass, Corners, Instances);
    }

    /** Records one draw over the picture of Pipeline, which takes no constants */
    static void Draw(FVulkanScenePass& Pass, EScenePipeline Pipeline);

    /** The same over the whole of Target, with the rendering around it */
    template <typename ConstantsType>
    static void DrawOver(FVulkanScenePass& Pass, struct FVulkanImage& Target, EScenePipeline Pipeline,
        const ConstantsType& Constants, bool bLoad)
    {
        BeginOver(Pass, Target, bLoad);
        Draw(Pass, Pipeline, Constants);
        vkCmdEndRendering(Pass.Commands);
    }

    /** The same for a Pipeline that takes no constants */
    static void DrawOver(FVulkanScenePass& Pass, struct FVulkanImage& Target, EScenePipeline Pipeline, bool bLoad);

    /** Draws the post process Index over the whole of Target, replacing what it holds */
    static void DrawPostProcess(
        FVulkanScenePass& Pass, struct FVulkanImage& Target, int32 Index, const struct FPostProcessConstants& Constants);

    /** Records the compute pipeline Pipeline with its Constants, over Groups groups across and down */
    template <typename ConstantsType>
    static void Dispatch(FVulkanScenePass& Pass, EScenePipeline Pipeline, const ConstantsType& Constants,
        VkExtent2D Groups = VkExtent2D(1, 1))
    {
        Pass.Bind(Pipeline);
        Pass.Pipelines->PushConstants(Pass.Commands, Constants);
        vkCmdDispatch(Pass.Commands, Groups.width, Groups.height, 1);
    }

    /** Where the run of Batches from Start ends; bShadows counts only the bits of cut-out, glass and water */
    [[nodiscard]] static int32 GetRunEnd(TArrayView<const MInstanceScene::FBatch> Batches, int32 Start, bool bShadows);

private:
    /** Records and counts one draw of the pipeline bound last, with Instances times Corners corners */
    static void DrawBound(FVulkanScenePass& Pass, uint32 Corners, uint32 Instances);

    /** Starts drawing into the whole of Target; with bLoad it keeps what Target holds */
    static void BeginOver(FVulkanScenePass& Pass, struct FVulkanImage& Target, bool bLoad);

    /** Marks each of one view's draws from FirstDraw on with the draw that starts its run */
    static void MarkRuns(TArrayView<const MInstanceScene::FBatch> Batches, bool bShadows,
        TArray<struct FDrawCommand>& Draws, int32 FirstDraw);

    /** True when Pipeline draws batches of State: solid ones, or water, or glass; the debug views draw all */
    [[nodiscard]] static bool IsDrawnBy(uint8 State, EScenePipeline Pipeline);

    /** The pipeline a run of draws with Pipeline binds, cut-out for a cut-out run */
    [[nodiscard]] static EScenePipeline GetRunPipeline(EScenePipeline Pipeline, bool bMasked);

    /** What a graph has in place of Pipeline; empty where the engine's own draws its meshes too */
    [[nodiscard]] static TOptional<EGraphPipeline> GetGraphPipeline(EScenePipeline Pipeline, bool bWind);
};
