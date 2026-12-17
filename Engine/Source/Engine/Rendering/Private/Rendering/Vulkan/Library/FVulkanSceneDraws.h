#pragma once

#include "CoreMinimal.h"
#include "Rendering/MInstanceScene.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// The draws and dispatches that the passes of a 3D scene record, and the indirect draws that show
// the placed meshes: one draw per batch and view, issued in runs that share a mesh page and a
// state, one call per run
//
//     const TArray<MInstanceScene::FBatch> Batches = FVulkanSceneDraws::WriteDraws(Pass, Instances, ViewCount, false);
//     Pass.Batches = Batches;
//     FVulkanSceneDraws::DrawBatches(Pass, 0, EScenePipeline::Mesh);
//     FVulkanSceneDraws::Draw(Pass, EScenePipeline::Sky, Constants);
class FVulkanSceneDraws final
{
public: // Functions
    FVulkanSceneDraws() = delete;

    /** Writes one set of draws per view for ViewCount views and gives the batches in drawing order. With bSecondCamera
     *  the last view is the camera's second pass */
    [[nodiscard]] static TArray<MInstanceScene::FBatch> WriteDraws(
        FVulkanScenePass& Pass, MInstanceScene& Instances, int32 ViewCount, bool bSecondCamera);

    /** Records one view's draws from FirstCommand with Pipeline: one call per run of batches sharing a page and a
     *  state, each run binding its own cut-out pipeline and face culling */
    static void DrawBatches(FVulkanScenePass& Pass, int32 FirstCommand, EScenePipeline Pipeline);

    /** Limits drawing to the scene's part of the target; gives that part's size, at least one pixel */
    static FVector2 SetSceneViewport(FVulkanScenePass& Pass);

    /** Records one draw of Pipeline with its Constants: Instances times Corners corners that its shader makes, the one
     *  triangle that covers the picture unless told otherwise */
    template <typename ConstantsType>
    static void Draw(FVulkanScenePass& Pass, EScenePipeline Pipeline, const ConstantsType& Constants,
        uint32 Corners = 3, uint32 Instances = 1)
    {
        Pass.Pipelines->Bind(Pass.Commands, Pipeline);
        Pass.Pipelines->PushConstants(Pass.Commands, Constants);
        DrawBound(Pass, Corners, Instances);
    }

    /** Records one draw over the picture of Pipeline, which takes no constants */
    static void Draw(FVulkanScenePass& Pass, EScenePipeline Pipeline);

    /** The same over the whole of Target, with the rendering around it; with bLoad it keeps what Target holds */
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

    /** Records the compute pipeline Pipeline with its Constants, over Groups groups across and down */
    template <typename ConstantsType>
    static void Dispatch(FVulkanScenePass& Pass, EScenePipeline Pipeline, const ConstantsType& Constants,
        VkExtent2D Groups = VkExtent2D(1, 1))
    {
        Pass.Pipelines->Bind(Pass.Commands, Pipeline);
        Pass.Pipelines->PushConstants(Pass.Commands, Constants);
        vkCmdDispatch(Pass.Commands, Groups.width, Groups.height, 1);
    }

private:
    /** Records and counts one draw of the pipeline bound last, with Instances times Corners corners */
    static void DrawBound(FVulkanScenePass& Pass, uint32 Corners, uint32 Instances);

    /** Starts drawing into the whole of Target; with bLoad it keeps what Target holds */
    static void BeginOver(FVulkanScenePass& Pass, struct FVulkanImage& Target, bool bLoad);

    /** Where the run of Batches that starts at Start ends: the batches after it in the same page and the same state,
     *  which one call draws. With bShadows only the cut-out bit of the state counts, since shadows draw every face */
    [[nodiscard]] static int32 GetRunEnd(TArrayView<const MInstanceScene::FBatch> Batches, int32 Start, bool bShadows);

    /** Marks each of one view's draws from FirstDraw on with the draw that starts its run */
    static void MarkRuns(TArrayView<const MInstanceScene::FBatch> Batches, bool bShadows,
        TArray<struct FDrawCommand>& Draws, int32 FirstDraw);

    /** The pipeline a run of draws with Pipeline binds: the cut-out one for a cut-out run of lit meshes or shadows */
    [[nodiscard]] static EScenePipeline GetRunPipeline(EScenePipeline Pipeline, bool bMasked);
};
