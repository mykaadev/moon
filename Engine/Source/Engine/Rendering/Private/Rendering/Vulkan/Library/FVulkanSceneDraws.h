#pragma once

#include "CoreMinimal.h"
#include "Rendering/MInstanceScene.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// The placed meshes sent to the GPU, and the indirect draws that show them: one draw per batch and
// view, issued in runs that share a mesh page and a state, one call per run
//
//     FVulkanSceneDraws::Upload(Pass.Commands, Device, Instances, Gpu, Frame);
//     const TArray<MInstanceScene::FBatch> Batches = FVulkanSceneDraws::WriteDraws(Pass, Instances, ViewCount, false);
//     Pass.Batches = Batches;
//     FVulkanSceneDraws::DrawBatches(Pass, 0, EScenePipeline::Mesh);
class FVulkanSceneDraws final
{
public: // Functions
    FVulkanSceneDraws() = delete;

    /** Sends Instances' changes since the last time to its GPU copy Gpu, in frame Frame; the whole of it when the copy is new or had to grow */
    static void Upload(VkCommandBuffer Commands, class MVulkanDevice& Device, MInstanceScene& Instances, FVulkanGpuScene& Gpu, uint64 Frame);

    /** Writes the draws of Instances into the view's draw buffers of the frame in flight, a set for each of ViewCount views, and each batch's draw; gives the batches in
     *  drawing order. With bSecondCamera the last view is the camera's second pass, whose runs split by state as the camera's do */
    [[nodiscard]] static TArray<MInstanceScene::FBatch> WriteDraws(const FVulkanScenePass& Pass, MInstanceScene& Instances, int32 ViewCount, bool bSecondCamera);

    /** Records the pass's draws for one view with Pipeline, whose draws start at FirstCommand: one call per run of batches in the same page and state, issued up to
     *  the last draw culling gave an instance. The shadow pipeline reads the positions alone and draws every face, binding the cut-out shadow pipeline and both vertex
     *  streams for a cut-out run; otherwise each run culls the faces its material hides, and with the lit mesh pipeline a cut-out run binds the cut-out one */
    static void DrawBatches(const FVulkanScenePass& Pass, int32 FirstCommand, EScenePipeline Pipeline);

private:
    /** Where the run of Batches that starts at Start ends: the batches after it in the same page and the same state, which one call draws. With bShadows only the
     *  cut-out bit of the state counts, since shadows draw every face */
    [[nodiscard]] static int32 GetRunEnd(TArrayView<const MInstanceScene::FBatch> Batches, int32 Start, bool bShadows);

    /** Marks the draws of one view in Draws, those of Batches from FirstDraw on, each with the draw that starts its run */
    static void MarkRuns(TArrayView<const MInstanceScene::FBatch> Batches, bool bShadows, TArray<struct FDrawCommand>& Draws, int32 FirstDraw);

    /** The pipeline a run of draws with Pipeline binds: the cut-out one for a cut-out run of lit meshes or shadows */
    [[nodiscard]] static EScenePipeline GetRunPipeline(EScenePipeline Pipeline, bool bMasked);
};
