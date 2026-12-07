#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"

#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

#include <cstddef>

void FVulkanSceneDraws::Upload(
    VkCommandBuffer Commands, MVulkanDevice& Device, MInstanceScene& Instances, FVulkanGpuScene& Gpu, uint64 Frame)
{
    ENGINE_TRACE_SCOPE("Render.Upload");
    using FPrimitive = MInstanceScene::FPrimitive;
    using FSection = MInstanceScene::FSection;

    // A copy that is new or too small is made twice the size needed, and sent whole
    const TArrayView<const FPrimitive> Primitives = Instances.GetPrimitives();
    const TArrayView<const FSection> Sections = Instances.GetSections();
    static constexpr VkBufferUsageFlags CopyUsage =
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    const bool bNewPrimitives = Device.ReserveBuffer(Gpu.Primitives,
        static_cast<uint64>(Primitives.Num()) * sizeof(FPrimitive), CopyUsage, false, "Primitives", 2.0f);
    const bool bNewSections = Device.ReserveBuffer(
        Gpu.Sections, static_cast<uint64>(Sections.Num()) * sizeof(FSection), CopyUsage, false, "Sections", 2.0f);
    const bool bWhole = bNewPrimitives || bNewSections;

    // The changed records in order, so neighbors go in one copy
    TArray<int32> ChangedPrimitives;
    TArray<int32> ChangedSections;
    if (bWhole)
    {
        ChangedPrimitives.Reserve(Primitives.Num());
        for (int32 Index = 0; Index < Primitives.Num(); ++Index)
        {
            ChangedPrimitives.Add(Index);
        }
        ChangedSections.Reserve(Sections.Num());
        for (int32 Index = 0; Index < Sections.Num(); ++Index)
        {
            ChangedSections.Add(Index);
        }
    }
    else
    {
        for (const int32 Index : Instances.GetChangedPrimitives())
        {
            ChangedPrimitives.Add(Index);
        }
        for (const int32 Index : Instances.GetChangedSections())
        {
            ChangedSections.Add(Index);
        }
        ChangedPrimitives.Sort();
        ChangedSections.Sort();
    }
    Instances.FinishChanges();
    const uint64 PrimitiveBytes = static_cast<uint64>(ChangedPrimitives.Num()) * sizeof(FPrimitive);
    const uint64 Bytes = PrimitiveBytes + static_cast<uint64>(ChangedSections.Num()) * sizeof(FSection);
    if (Bytes == 0)
    {
        return;
    }

    // Each record written into this frame's staging buffer, the primitives first, and copied from there to its place
    const int32 Slot = static_cast<int32>(Frame % 2);
    Device.ReserveBuffer(Gpu.Staging[Slot], Bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, "Scene changes");
    FVulkanBuffer& Staging = *Gpu.Staging[Slot];
    FPrimitive* const StagedPrimitives = static_cast<FPrimitive*>(Staging.Mapped);
    FSection* const StagedSections = reinterpret_cast<FSection*>(static_cast<uint8*>(Staging.Mapped) + PrimitiveBytes);
    TArray<VkBufferCopy> PrimitiveCopies;
    TArray<VkBufferCopy> SectionCopies;
    const auto Stage = [](TArray<VkBufferCopy>& Copies, uint64 Source, uint64 Target, uint64 Size)
    {
        if (!Copies.IsEmpty() && Copies.Last().srcOffset + Copies.Last().size == Source
            && Copies.Last().dstOffset + Copies.Last().size == Target)
        {
            Copies.Last().size += Size;
            return;
        }
        Copies.Add({.srcOffset = Source, .dstOffset = Target, .size = Size});
    };
    for (int32 Staged = 0; Staged < ChangedPrimitives.Num(); ++Staged)
    {
        const int32 Index = ChangedPrimitives[Staged];
        StagedPrimitives[Staged] = Primitives[Index];
        StagedPrimitives[Staged].UploadFrame = static_cast<uint32>(Frame);
        Stage(PrimitiveCopies, static_cast<uint64>(Staged) * sizeof(FPrimitive),
            static_cast<uint64>(Index) * sizeof(FPrimitive), sizeof(FPrimitive));
    }
    for (int32 Staged = 0; Staged < ChangedSections.Num(); ++Staged)
    {
        const int32 Index = ChangedSections[Staged];
        StagedSections[Staged] = Sections[Index];
        Stage(SectionCopies, PrimitiveBytes + static_cast<uint64>(Staged) * sizeof(FSection),
            static_cast<uint64>(Index) * sizeof(FSection), sizeof(FSection));
    }
    Device.FlushBuffer(Staging);
    const FGpuAccess Written[] = {{.Buffer = Gpu.Primitives.Get(), .Use = EGpuUse::TransferWrite},
        {.Buffer = Gpu.Sections.Get(), .Use = EGpuUse::TransferWrite}};
    FVulkanBarriers::Use(Commands, Frame, Written);
    if (!PrimitiveCopies.IsEmpty())
    {
        vkCmdCopyBuffer(Commands, Staging.Buffer, Gpu.Primitives->Buffer, static_cast<uint32>(PrimitiveCopies.Num()),
            PrimitiveCopies.GetData());
    }
    if (!SectionCopies.IsEmpty())
    {
        vkCmdCopyBuffer(Commands, Staging.Buffer, Gpu.Sections->Buffer, static_cast<uint32>(SectionCopies.Num()),
            SectionCopies.GetData());
    }
}

TArray<MInstanceScene::FBatch> FVulkanSceneDraws::WriteDraws(
    const FVulkanScenePass& Pass, MInstanceScene& Instances, int32 ViewCount, bool bSecondCamera)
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
    FVulkanViewState& State = *Pass.State;
    const int32 Slot = Pass.Slot;
    const TArrayView<const MInstanceScene::FBatch> All = Instances.GetBatches();
    const uint64 Count = static_cast<uint64>(Instances.GetSectionCount());
    const uint64 Lists = static_cast<uint64>(ViewCount);
    Device.ReserveBuffer(State.Visible[Slot], Lists * Count * sizeof(uint32), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false,
        "Visible sections");
    Device.ReserveBuffer(State.DrawCommands[Slot], Lists * static_cast<uint64>(BatchCount) * sizeof(FDrawCommand),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT, true, "Draws");
    Device.ReserveBuffer(State.BatchDraws[Slot], static_cast<uint64>(All.Num()) * sizeof(FBatchDraw),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Batch draws");

    // Written here first: the draws' memory is for the GPU, and reading it back is slow
    TArray<FDrawCommand> Draws;
    Draws.SetNum(ViewCount * BatchCount);
    FBatchDraw* const BatchDraws = static_cast<FBatchDraw*>(State.BatchDraws[Slot]->Mapped);
    Batches.Reserve(BatchCount);
    uint32 FirstInstance = 0;
    for (int32 Draw = 0; Draw < BatchCount; ++Draw)
    {
        const MInstanceScene::FBatch& Batch = All[Order[Draw]];
        Draws[Draw] = {.IndexCount = Batch.IndexCount,
            .InstanceCount = 0,
            .FirstIndex = Batch.FirstIndex,
            .VertexOffset = Batch.VertexOffset,
            .FirstInstance = FirstInstance,
            .RunStart = 0,
            .DrawCount = 0,
            .Unused = 0};
        BatchDraws[Order[Draw]] = {.Draw = static_cast<uint32>(Draw),
            .LodError = Batch.LodError,
            .NextLodError = Batch.NextLodError,
            .Unused = 0};
        FirstInstance += static_cast<uint32>(Batch.Count);
        Batches.Add(Batch);
    }

    // Each other view has the same draws, with a visible list of its own after the camera's. Each draw knows the run it
    // is issued in: the camera's runs, also those of its second pass, split by state, the cascades' by page and cut-out
    // alone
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
    FDrawCommand* const Mapped = static_cast<FDrawCommand*>(State.DrawCommands[Slot]->Mapped);
    for (int32 Draw = 0; Draw < Draws.Num(); ++Draw)
    {
        Mapped[Draw] = Draws[Draw];
    }
    Device.FlushBuffer(*State.DrawCommands[Slot]);
    Device.FlushBuffer(*State.BatchDraws[Slot]);
    return Batches;
}

void FVulkanSceneDraws::DrawBatches(const FVulkanScenePass& Pass, int32 FirstCommand, EScenePipeline Pipeline)
{
    const TArrayView<const MInstanceScene::FBatch> Batches = Pass.Batches;
    const VkCommandBuffer Commands = Pass.Commands;
    const VkDeviceSize Offsets[] = {0, 0};
    const bool bShadows = Pipeline == EScenePipeline::Shadow;
    TOptional<EScenePipeline> Bound;
    int32 Start = 0;
    while (Start < Batches.Num())
    {
        const MInstanceScene::FBatch& First = Batches[Start];
        const int32 End = GetRunEnd(Batches, Start, bShadows);
        const bool bMasked = (First.State & MInstanceScene::StateMasked) != 0;
        const EScenePipeline RunPipeline = GetRunPipeline(Pipeline, bMasked);
        if (!Bound.IsSet() || Bound.GetValue() != RunPipeline)
        {
            // Push constants stay across pipelines of the same layout
            Pass.Pipelines->Bind(Commands, RunPipeline);
            Bound = RunPipeline;
            if (RunPipeline == EScenePipeline::MaskedShadow)
            {
                // Shadows draw every face. Binding the plain shadow pipeline, whose faces are fixed, drops these, so
                // each bind sets them again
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
            const bool bTwoSided = (First.State & MInstanceScene::StateTwoSided) != 0;
            const bool bMirrored = (First.State & MInstanceScene::StateMirrored) != 0;
            vkCmdSetCullMode(Commands, bTwoSided ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT);
            vkCmdSetFrontFace(Commands, bMirrored ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE);
        }
        const bool bPositions = RunPipeline == EScenePipeline::Shadow;
        const FMeshPage& Page = Pass.Device->GetMeshPage(First.Page);
        const VkBuffer Streams[] = {Page.Positions->Buffer, Page.Attributes->Buffer};
        vkCmdBindVertexBuffers(Commands, 0, bPositions ? 1 : 2, Streams, Offsets);
        vkCmdBindIndexBuffer(Commands, Page.Indices->Buffer, 0, VK_INDEX_TYPE_UINT32);

        // The run's first draw holds how many of its draws culling left work in; the rest are not issued
        const VkDeviceSize Offset = static_cast<VkDeviceSize>(FirstCommand + Start) * sizeof(FDrawCommand);
        const VkBuffer Draws = Pass.State->DrawCommands[Pass.Slot]->Buffer;
        vkCmdDrawIndexedIndirectCount(Commands, Draws, Offset, Draws, Offset + offsetof(FDrawCommand, DrawCount),
            static_cast<uint32>(End - Start), sizeof(FDrawCommand));
        Pass.Frames->CountDraws(1);
        Start = End;
    }
}

int32 FVulkanSceneDraws::GetRunEnd(TArrayView<const MInstanceScene::FBatch> Batches, int32 Start, bool bShadows)
{
    // The batches are sorted by page, then by state, so a page's draws lie side by side, and within it those of each
    // state, the cut-out ones last
    static constexpr int32 MostDrawsPerCall = 65535;
    const uint8 Bits = bShadows ? MInstanceScene::StateMasked : 0xFF;
    const MInstanceScene::FBatch& First = Batches[Start];
    int32 End = Start + 1;
    while (End < Batches.Num() && End - Start < MostDrawsPerCall && Batches[End].Page == First.Page
        && ((Batches[End].State ^ First.State) & Bits) == 0)
    {
        ++End;
    }
    return End;
}

void FVulkanSceneDraws::MarkRuns(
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

EScenePipeline FVulkanSceneDraws::GetRunPipeline(EScenePipeline Pipeline, bool bMasked)
{
    // A cut-out run reads its texture to drop pixels; the debug entries cut out by themselves
    if (bMasked && Pipeline == EScenePipeline::Shadow)
    {
        return EScenePipeline::MaskedShadow;
    }
    if (bMasked && Pipeline == EScenePipeline::Mesh)
    {
        return EScenePipeline::MaskedMesh;
    }
    return Pipeline;
}

FVector2 FVulkanSceneDraws::SetSceneViewport(const FVulkanScenePass& Pass)
{
    const FDrawScene& Scene = *Pass.Scene;
    const FVector2 Position = Scene.ViewportPosition;
    const FVector2 Size{FMath::Max(Scene.ViewportSize.X, 1.0f), FMath::Max(Scene.ViewportSize.Y, 1.0f)};
    const VkViewport Viewport{Position.X, Position.Y, Size.X, Size.Y, 0.0f, 1.0f};
    const VkOffset2D Corner{
        static_cast<int32>(FMath::Max(Position.X, 0.0f)), static_cast<int32>(FMath::Max(Position.Y, 0.0f))};
    const VkRect2D Scissor{Corner, Pass.Size};
    vkCmdSetViewport(Pass.Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Pass.Commands, 0, 1, &Scissor);
    return Size;
}
