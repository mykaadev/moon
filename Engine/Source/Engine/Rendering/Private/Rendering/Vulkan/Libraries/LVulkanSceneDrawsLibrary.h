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

    /** Records Draws of the camera with Pipeline, one after the other, each whole before the next */
    static void DrawInOrder(FVulkanScenePass& Pass, TArrayView<const int32> Draws, EScenePipeline Pipeline);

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

    /** Draws the last picture of the post processes over the bound target */
    static void DrawPostComposite(FVulkanScenePass& Pass, const struct FPostProcessInput& Input);

    /** Records the compute pipeline Pipeline with its Constants, over Groups groups across and down */
    template <typename ConstantsType>
    static void Dispatch(FVulkanScenePass& Pass, EScenePipeline Pipeline, const ConstantsType& Constants,
        VkExtent2D Groups = VkExtent2D(1, 1))
    {
        Pass.Bind(Pipeline);
        Pass.Pipelines->PushConstants(Pass.Commands, Constants);
        vkCmdDispatch(Pass.Commands, Groups.width, Groups.height, 1);
    }

    /** Where the run of Batches from Start ends, which for glass is after one, so that each has its turn; bShadows counts only the bits of cut-out, glass and water */
    [[nodiscard]] static int32 GetRunEnd(TArrayView<const MInstanceScene::FBatch> Batches, int32 Start, bool bShadows);

private: // Types
    /** What the last run of draws bound, so that the next one binds only what differs */
    struct FBound final
    {
        /** Its pipeline, and the graph whose shader that is or 0 */
        TOptional<EScenePipeline> Pipeline;
        uint32 Graph = 0;

        /** Its mesh pages, for the corners and for the indices */
        int32 Page = IndexNone;
        int32 IndexPage = IndexNone;
    };

private: // Functions
    /** Records the run of one view's draws from Start to End with Pipeline; FirstCommand is the first draw of the view */
    static void DrawRun(FVulkanScenePass& Pass, int32 FirstCommand, int32 Start, int32 End, EScenePipeline Pipeline, FBound& Bound);

    /** Records and counts one draw of the pipeline bound last, with Instances times Corners corners */
    static void DrawBound(FVulkanScenePass& Pass, uint32 Corners, uint32 Instances);

    /** Starts drawing into the whole of Target; with bLoad it keeps what Target holds */
    static void BeginOver(FVulkanScenePass& Pass, struct FVulkanImage& Target, bool bLoad);

    /** Marks each of one view's draws from FirstDraw on with the draw that starts its run */
    static void MarkRuns(TArrayView<const MInstanceScene::FBatch> Batches, bool bShadows,
        TArray<struct FDrawCommand>& Draws, int32 FirstDraw);

    /** True when Pipeline draws batches of State in a lit view: solid ones, or water */
    [[nodiscard]] static bool IsDrawnBy(uint8 State, EScenePipeline Pipeline);

    /** The pipeline a run of draws with Pipeline binds, cut-out for a cut-out run */
    [[nodiscard]] static EScenePipeline GetRunPipeline(EScenePipeline Pipeline, bool bMasked);

    /** What a graph has in place of Pipeline; empty where the engine's own draws its meshes too */
    [[nodiscard]] static TOptional<EGraphPipeline> GetGraphPipeline(EScenePipeline Pipeline, bool bWind);
};
