#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"

#include "Assets/Materials/Libraries/LMaterialsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanClustersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanVisibilityLibrary.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFramePipelines.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <cstddef>

TArray<MInstanceScene::FBatch> LVulkanSceneDrawsLibrary::WriteDraws(
    FVulkanScenePass& Pass, MInstanceScene& Instances, int32 ViewCount, bool bSecondCamera)
{
    ENGINE_TRACE_SCOPE("Render.Draws");
    TArray<MInstanceScene::FBatch> Batches;
    const TArrayView<const int32> Order = Instances.GetBatchOrder();
    const int32 BatchCount = Order.Num();
    if (BatchCount == 0)
    {
        return Batches;
    }

    // Each draw's sections follow those of the draws before it in each view's visible list
    MVulkanDevice& Device = *Pass.Device;
    FVulkanViewSlot& InFlight = Pass.GetSlot();
    const TArrayView<const MInstanceScene::FBatch> All = Instances.GetBatches();
    const uint64 Count = static_cast<uint64>(Instances.GetSectionCount());
    const uint64 Lists = static_cast<uint64>(ViewCount);
    Device.ReserveBuffer(InFlight.DrawCommands, Lists * static_cast<uint64>(BatchCount) * sizeof(FDrawCommand),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT, true, "Draws");
    Device.ReserveBuffer(InFlight.BatchDraws, static_cast<uint64>(All.Num()) * sizeof(FBatchDraw),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Batch draws");

    // Written here first: the draws' memory is for the GPU, and reading it back is slow
    TArray<FDrawCommand> Draws;
    Draws.SetNum(ViewCount * BatchCount);
    FBatchDraw* const BatchDraws = static_cast<FBatchDraw*>(InFlight.BatchDraws->Mapped);
    Batches.Reserve(BatchCount);
    uint32 FirstInstance = 0;
    for (int32 Draw = 0; Draw < BatchCount; ++Draw)
    {
        const MInstanceScene::FBatch& Batch = All[Order[Draw]];
        FDrawCommand& Command = Draws[Draw];
        Command.IndexCount = Batch.Run.IndexCount;
        Command.FirstIndex = Batch.Run.FirstIndex;
        Command.VertexOffset = Batch.Run.VertexOffset;
        Command.FirstInstance = FirstInstance;
        FBatchDraw BatchDraw;
        BatchDraw.Corner = Batch.Run.Corner;
        BatchDraw.Draw = static_cast<uint32>(Draw);
        if (LVulkanClustersLibrary::HasClusters(Batch))
        {
            BatchDraw.Clusters = Batch.Run.Clusters;
            BatchDraw.ClusterCount = Batch.Run.ClusterCount;
            BatchDraw.MostShown = Batch.Run.MostShown;
            BatchDraw.LeastError = Batch.Run.LeastError;
            BatchDraw.Groups = Batch.Run.Groups;
            BatchDraw.GroupCount = Batch.Run.GroupCount;
            BatchDraw.Blocks = Batch.Run.Blocks;
            BatchDraw.DetailCenter = Batch.Run.DetailCenter;
            BatchDraw.DetailRadius = Batch.Run.DetailRadius;
        }
        BatchDraw.ClusterFlags = Batch.Run.ClusterFlags;
        BatchDraws[Order[Draw]] = BatchDraw;
        FirstInstance += static_cast<uint32>(Batch.Count);
        Batches.Add(Batch);
    }

    // Each other view has the same draws, with its own visible list after the camera's
    MarkRuns(Batches, false, Draws, 0);
    for (int32 View = 1; View < ViewCount; ++View)
    {
        for (int32 Batch = 0; Batch < BatchCount; ++Batch)
        {
            FDrawCommand& Copy = Draws[View * BatchCount + Batch];
            Copy = Draws[Batch];
            Copy.FirstInstance += static_cast<uint32>(static_cast<uint64>(View) * Count);
        }
        const bool bCamera = bSecondCamera && View == ViewCount - 1;
        MarkRuns(Batches, !bCamera, Draws, View * BatchCount);
    }

    // The clusters' sections follow those of every view
    LVulkanClustersLibrary::Plan(Pass, Batches, ViewCount, bSecondCamera, Draws);
    Pass.Clusters.FirstVisible = static_cast<uint32>(Lists * Count);
    Device.ReserveBuffer(InFlight.Visible, (Lists * Count + Pass.Clusters.DrawCapacity) * sizeof(uint32),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Visible sections");
    FDrawCommand* const Mapped = static_cast<FDrawCommand*>(InFlight.DrawCommands->Mapped);
    for (int32 Draw = 0; Draw < Draws.Num(); ++Draw)
    {
        Mapped[Draw] = Draws[Draw];
    }
    Device.FlushBuffer(*InFlight.DrawCommands);
    Device.FlushBuffer(*InFlight.BatchDraws);
    LVulkanVisibilityLibrary::WriteSources(Pass, All);
    return Batches;
}

void LVulkanSceneDrawsLibrary::DrawBatches(FVulkanScenePass& Pass, int32 FirstCommand, EScenePipeline Pipeline)
{
    const TArrayView<const MInstanceScene::FBatch> Batches = Pass.Batches;
    const bool bShadows = Pipeline == EScenePipeline::Shadow;
    const bool bDebug = !bShadows && Pass.Scene->View.Look.Surfaces != EViewSurfaces::Lit;
    FBound Bound;
    for (int32 Start = 0; Start < Batches.Num();)
    {
        const int32 End = GetRunEnd(Batches, Start, bShadows);
        if (bDebug || IsDrawnBy(Batches[Start].Run.State, Pipeline))
        {
            DrawRun(Pass, FirstCommand, Start, End, Pipeline, Bound);
        }
        Start = End;
    }
}

void LVulkanSceneDrawsLibrary::DrawInOrder(FVulkanScenePass& Pass, TArrayView<const int32> Draws, EScenePipeline Pipeline)
{
    FBound Bound;
    for (const int32 Draw : Draws)
    {
        // Beside what the second pass of occlusion culling found of it, so nothing nearer comes in between
        DrawRun(Pass, 0, Draw, Draw + 1, Pipeline, Bound);
        if (Pass.bTwoPasses)
        {
            DrawRun(Pass, Pass.SecondView * Pass.Batches.Num(), Draw, Draw + 1, Pipeline, Bound);
        }
    }
}

void LVulkanSceneDrawsLibrary::DrawRun(
    FVulkanScenePass& Pass, int32 FirstCommand, int32 Start, int32 End, EScenePipeline Pipeline, FBound& Bound)
{
    const VkCommandBuffer Commands = Pass.Commands;
    const MInstanceScene::FMeshSection& Run = Pass.Batches[Start].Run;
    const bool bShadows = Pipeline == EScenePipeline::Shadow;
    const bool bMasked = (Run.State & MInstanceScene::StateMasked) != 0;
    const EScenePipeline RunPipeline = GetRunPipeline(Pipeline, bMasked);
    const TOptional<EGraphPipeline> Own = Run.Graph != 0 ? GetGraphPipeline(RunPipeline, Pass.Wind != 0) : TOptional<EGraphPipeline>();
    const uint32 Graph = Own.IsSet() ? Run.Graph : 0;
    if (!Bound.Pipeline.IsSet() || Bound.Pipeline.GetValue() != RunPipeline || Bound.Graph != Graph)
    {
        // Push constants stay across pipelines of the same layout
        if (Own.IsSet())
        {
            Pass.Pipelines->BindGraph(Commands, Pass.Meshes->GetGraph(Graph), Own.GetValue());
        }
        else
        {
            Pass.Bind(RunPipeline);
        }
        Bound = FBound();
        Bound.Pipeline = RunPipeline;
        Bound.Graph = Graph;
        if (RunPipeline == EScenePipeline::MaskedShadow)
        {
            // Shadows draw every face; each bind sets these again, as the plain pipeline drops them
            vkCmdSetCullMode(Commands, VK_CULL_MODE_NONE);
            vkCmdSetFrontFace(Commands, VK_FRONT_FACE_COUNTER_CLOCKWISE);
        }
    }
    if (bShadows && bMasked)
    {
        Pass.Frames->CountMaskedShadowDraws(1);
    }
    else if (!bShadows)
    {
        // A mirrored mesh's triangles wind the other way, so its front faces do too
        const bool bTwoSided = (Run.State & MInstanceScene::StateTwoSided) != 0;
        const bool bMirrored = (Run.State & MInstanceScene::StateMirrored) != 0;
        vkCmdSetCullMode(Commands, bTwoSided ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT);
        vkCmdSetFrontFace(Commands, bMirrored ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE);
    }
    if (Bound.Page != Run.Page)
    {
        const VkDeviceSize Offsets[] = {0, 0};
        const bool bPositions = RunPipeline == EScenePipeline::Shadow || RunPipeline == EScenePipeline::Visible
            || RunPipeline == EScenePipeline::WaterDepth;
        const FMeshPage& Page = Pass.Meshes->GetMeshPage(Run.Page);
        const VkBuffer Streams[] = {Page.Positions->Buffer, Page.Attributes->Buffer};
        vkCmdBindVertexBuffers(Commands, 0, bPositions ? 1 : 2, Streams, Offsets);
        Bound.Page = Run.Page;
    }
    if (Bound.IndexPage != Run.IndexPage)
    {
        vkCmdBindIndexBuffer(Commands, Pass.Meshes->GetMeshPage(Run.IndexPage).Indices->Buffer, 0, VK_INDEX_TYPE_UINT32);
        Bound.IndexPage = Run.IndexPage;
    }

    // Casters are drawn into the pages they lie in, which culling makes draws of its own for
    if (!bShadows)
    {
        // The run's first draw holds how many of its draws culling left work in; the rest are not issued
        const VkDeviceSize Offset = static_cast<VkDeviceSize>(FirstCommand + Start) * sizeof(FDrawCommand);
        const VkBuffer Draws = Pass.GetSlot().DrawCommands->Buffer;
        vkCmdDrawIndexedIndirectCount(Commands, Draws, Offset, Draws, Offset + offsetof(FDrawCommand, DrawCount),
            static_cast<uint32>(End - Start), sizeof(FDrawCommand));
        Pass.Frames->CountDraws(1);
    }
    LVulkanClustersLibrary::Draw(Pass, FirstCommand + Start);
}

void LVulkanSceneDrawsLibrary::Draw(FVulkanScenePass& Pass, EScenePipeline Pipeline)
{
    Pass.Bind(Pipeline);
    DrawBound(Pass, 3, 1);
}

void LVulkanSceneDrawsLibrary::DrawOver(FVulkanScenePass& Pass, FVulkanImage& Target, EScenePipeline Pipeline, bool bLoad)
{
    BeginOver(Pass, Target, bLoad);
    Draw(Pass, Pipeline);
    vkCmdEndRendering(Pass.Commands);
}

void LVulkanSceneDrawsLibrary::DrawPostProcess(
    FVulkanScenePass& Pass, FVulkanImage& Target, int32 Index, const FPostProcessConstants& Constants)
{
    BeginOver(Pass, Target, false);
    const MVulkanFramePipelines& Pipelines = Pass.Frames->GetPipelines();
    Pipelines.BindPostProcess(Pass.Commands, Index);
    Pipelines.PushConstants(Pass.Commands, Constants);
    DrawBound(Pass, 3, 1);
    vkCmdEndRendering(Pass.Commands);
}

void LVulkanSceneDrawsLibrary::DrawPostComposite(FVulkanScenePass& Pass, const FPostProcessInput& Input)
{
    const MVulkanFramePipelines& Pipelines = Pass.Frames->GetPipelines();
    Pipelines.Bind(Pass.Commands, EFramePipeline::PostComposite);
    Pipelines.PushConstants(Pass.Commands, Input);
    DrawBound(Pass, 3, 1);
}

void LVulkanSceneDrawsLibrary::DrawBound(FVulkanScenePass& Pass, uint32 Corners, uint32 Instances)
{
    vkCmdDraw(Pass.Commands, Corners, Instances, 0, 0);
    Pass.Frames->CountDraws(1);
}

void LVulkanSceneDrawsLibrary::BeginOver(FVulkanScenePass& Pass, FVulkanImage& Target, bool bLoad)
{
    LVulkanPipelinesLibrary::BeginRendering(Pass.Commands, VkRect2D(VkOffset2D(0, 0), Target.Extent), Target.View,
        VK_NULL_HANDLE, bLoad ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_DONT_CARE);
    LVulkanPipelinesLibrary::SetFullViewport(Pass.Commands, Target.Extent);
}

int32 LVulkanSceneDrawsLibrary::GetRunEnd(TArrayView<const MInstanceScene::FBatch> Batches, int32 Start, bool bShadows)
{
    // Batches are sorted by their pages, then state, the cut-out ones last, then the graph that draws them
    static constexpr int32 MostDrawsPerCall = 65535;
    static constexpr uint8 PlainBits = MInstanceScene::StateTwoSided | MInstanceScene::StateMirrored;
    const uint8 Bits = bShadows ? static_cast<uint8>(~PlainBits) : 0xFF;
    const MInstanceScene::FBatch& First = Batches[Start];
    int32 End = Start + 1;
    if (!bShadows && LMaterialsLibrary::GetRules(MInstanceScene::GetKind(First.Run.State)).bSorted)
    {
        return End;
    }
    while (End < Batches.Num() && End - Start < MostDrawsPerCall && Batches[End].Run.Page == First.Run.Page
        && Batches[End].Run.IndexPage == First.Run.IndexPage && Batches[End].Run.Graph == First.Run.Graph
        && ((Batches[End].Run.State ^ First.Run.State) & Bits) == 0)
    {
        ++End;
    }
    return End;
}

void LVulkanSceneDrawsLibrary::MarkRuns(
    TArrayView<const MInstanceScene::FBatch> Batches, bool bShadows, TArray<FDrawCommand>& Draws, int32 FirstDraw)
{
    for (int32 Start = 0; Start < Batches.Num();)
    {
        const int32 End = GetRunEnd(Batches, Start, bShadows);
        for (int32 Batch = Start; Batch < End; ++Batch)
        {
            Draws[FirstDraw + Batch].RunStart = static_cast<uint32>(Start);
        }
        Start = End;
    }
}

bool LVulkanSceneDrawsLibrary::IsDrawnBy(uint8 State, EScenePipeline Pipeline)
{
    const EMaterialKind Kind = MInstanceScene::GetKind(State);
    switch (Pipeline)
    {
    case EScenePipeline::Water:
    case EScenePipeline::MovingWater:
    case EScenePipeline::WaterDepth:
        return Kind == EMaterialKind::Water;
    default:
        return Kind == EMaterialKind::Solid;
    }
}

EScenePipeline LVulkanSceneDrawsLibrary::GetRunPipeline(EScenePipeline Pipeline, bool bMasked)
{
    // A cut-out run reads its texture to drop pixels; the debug entries cut out by themselves
    if (bMasked && Pipeline == EScenePipeline::Shadow)
    {
        return EScenePipeline::MaskedShadow;
    }
    if (bMasked && Pipeline == EScenePipeline::Visible)
    {
        return EScenePipeline::MaskedVisible;
    }
    if (bMasked && Pipeline == EScenePipeline::Mesh)
    {
        return EScenePipeline::MaskedMesh;
    }
    if (bMasked && Pipeline == EScenePipeline::MovingMesh)
    {
        return EScenePipeline::MovingMaskedMesh;
    }
    return Pipeline;
}

TOptional<EGraphPipeline> LVulkanSceneDrawsLibrary::GetGraphPipeline(EScenePipeline Pipeline, bool bWind)
{
    switch (Pipeline)
    {
    case EScenePipeline::MaskedVisible:
        return bWind ? EGraphPipeline::HolesInWind : EGraphPipeline::Holes;
    case EScenePipeline::MaskedShadow:
        return bWind ? EGraphPipeline::HoleShadowsInWind : EGraphPipeline::HoleShadows;
    case EScenePipeline::Glass:
        return bWind ? EGraphPipeline::GlassInWind : EGraphPipeline::Glass;
    default:
        return {};
    }
}

FVector2 LVulkanSceneDrawsLibrary::SetSceneViewport(FVulkanScenePass& Pass)
{
    const FDrawScene& Scene = *Pass.Scene;
    const FVector2 Position = Scene.ViewportPosition;
    const FVector2 Size = FVector2(LMathLibrary::Max(Scene.ViewportSize.X, 1.0f), LMathLibrary::Max(Scene.ViewportSize.Y, 1.0f));
    const VkViewport Viewport = VkViewport(Position.X, Position.Y, Size.X, Size.Y, 0.0f, 1.0f);
    const VkOffset2D Corner = VkOffset2D(
        static_cast<int32>(LMathLibrary::Max(Position.X, 0.0f)), static_cast<int32>(LMathLibrary::Max(Position.Y, 0.0f)));
    const VkRect2D Scissor = VkRect2D(Corner, Pass.Size);
    vkCmdSetViewport(Pass.Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Pass.Commands, 0, 1, &Scissor);
    return Size;
}
