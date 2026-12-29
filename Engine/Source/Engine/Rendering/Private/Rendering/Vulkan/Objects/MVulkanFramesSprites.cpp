#include "Rendering/Vulkan/Objects/MVulkanFrames.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Types/FPostProcessDesc.h"
#include "Rendering/Types/RenderingTypes.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFlatLights.h"
#include "Rendering/Vulkan/Objects/MVulkanFlatPosts.h"
#include "Rendering/Vulkan/Objects/MVulkanScene.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Objects/MVulkanTiles.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

TResult<void> MVulkanFrames::AddPostProcess(const FPostProcessDesc& Desc)
{
    return Scene->AddPostProcess(Desc);
}

const MVulkanScenePipelines& MVulkanFrames::GetPipelines() const
{
    return Scene->GetPipelines();
}

const MVulkanTiles& MVulkanFrames::GetTiles() const
{
    return *Tiles;
}

TResult<void> MVulkanFrames::ReloadShader(FStringView Name, TArrayView<const uint32> Spirv)
{
    return Scene->ReloadShader(Name, Spirv);
}

void MVulkanFrames::RecordPasses(VkCommandBuffer Commands, FFrameSlot& Slot, const FDrawList& List)
{
    // How many scenes each target has had this frame, by its serial
    TMap<uint64, int32> ScenesOfTarget;
    TMap<uint64, int32> FlatViewsOfTarget;
    for (const FDrawPass& Pass : List.Passes)
    {
        if (Pass.Batches.IsEmpty() && Pass.Overs.IsEmpty() && !Pass.Clear.IsSet() && !Pass.Scene.IsSet())
        {
            continue;
        }
        // The frame's own image is named 0
        FVulkanImage& Target = Pass.Target != nullptr ? *Pass.Target : *FrameImage;
        const uint64 TargetSerial = Pass.Target != nullptr ? Pass.Target->Serial : 0;
        uint64 ViewKey = 0;
        if (Pass.Scene.IsSet())
        {
            int32& Index = ScenesOfTarget.FindOrAdd(TargetSerial);
            ViewKey = (TargetSerial << 8) | static_cast<uint64>(LMathLibrary::Min(Index, 255));
            ++Index;
            Scene->Record(Commands, *this, Pass.Scene.GetValue(), ViewKey, TargetSerial, FrameNumber);
        }
        TArray<uint32> Lights;
        for (int32 View = 0; View < Pass.FlatViews.Num(); ++View)
        {
            int32& Index = FlatViewsOfTarget.FindOrAdd(TargetSerial);
            Lights.Add(FlatLights->Record(Commands, *this, List, Pass, View, *Slot.Vertices, *Slot.Indices,
                (TargetSerial << 8) | static_cast<uint64>(LMathLibrary::Min(Index, 255)), Current, FrameNumber));
            ++Index;
        }
        RecordPass(Commands, Slot, List, Pass, Target, ViewKey, Lights);

        // A drawn target is ready to be read, by later passes or the UI
        if (Pass.Target != nullptr)
        {
            LVulkanBarriersLibrary::Use(Commands, FrameNumber, FGpuAccess(Target, EGpuUse::ShaderRead));
        }
    }
}

void MVulkanFrames::RecordPass(
    VkCommandBuffer Commands, FFrameSlot& Slot, const FDrawList& List, const FDrawPass& Pass, FVulkanImage& Target, uint64 ViewKey, TArrayView<const uint32> Lights)
{
    const uint64 TargetSerial = Pass.Target != nullptr ? Pass.Target->Serial : 0;
    LVulkanBarriersLibrary::Use(Commands, FrameNumber, FGpuAccess(Target, EGpuUse::ColorTarget));
    const FColor Clear = Pass.Clear.IsSet() ? Pass.Clear.GetValue() : FColor::Black();
    VkClearColorValue ClearColor;
    ClearColor.float32[0] = Clear.R / 255.0f;
    ClearColor.float32[1] = Clear.G / 255.0f;
    ClearColor.float32[2] = Clear.B / 255.0f;
    ClearColor.float32[3] = Clear.A / 255.0f;
    Device.BeginLabel(Commands, Pass.Target != nullptr ? "Render target" : "Frame");
    LVulkanPipelinesLibrary::BeginRendering(Commands, VkRect2D(VkOffset2D(0, 0), Target.Extent), Target.View, VK_NULL_HANDLE,
        Pass.Clear.IsSet() ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD, ClearColor);
    if (Pass.Scene.IsSet())
    {
        const MGpuZone Zone(*this, Commands, "GPU.Tonemap");
        Scene->Composite(Commands, *this, Pass.Scene.GetValue(), ViewKey);
    }

    // Post processes read what is drawn by then, so the drawing stops for each
    int32 Drawn = 0;
    const TArrayView<const FDrawBatch> Batches = Pass.Batches;
    for (int32 Index = 0; Index < Pass.Overs.Num(); ++Index)
    {
        const FDrawOver& Over = Pass.Overs[Index];
        RecordBatches(Commands, Slot, List, Batches.Slice(Drawn, Over.BatchCount - Drawn), Target, Lights);
        vkCmdEndRendering(Commands);
        FlatPosts->Record(Commands, *this, Over, Target, (TargetSerial << 8) | static_cast<uint64>(LMathLibrary::Min(Index, 255)), FrameNumber);
        LVulkanPipelinesLibrary::BeginRendering(
            Commands, VkRect2D(VkOffset2D(0, 0), Target.Extent), Target.View, VK_NULL_HANDLE, VK_ATTACHMENT_LOAD_OP_LOAD);
        Drawn = Over.BatchCount;
    }
    RecordBatches(Commands, Slot, List, Batches.Slice(Drawn, Batches.Num() - Drawn), Target, Lights);

    // The scene's shapes on top come last, over the 2D drawing too
    if (Pass.Scene.IsSet())
    {
        Scene->DrawForeground(Commands, *this, Pass.Scene.GetValue(), ViewKey);
    }
    vkCmdEndRendering(Commands);
    Device.EndLabel(Commands);
}

void MVulkanFrames::RecordBatches(
    VkCommandBuffer Commands, FFrameSlot& Slot, const FDrawList& List, TArrayView<const FDrawBatch> Batches, const FVulkanImage& Target, TArrayView<const uint32> Lights)
{
    if (Batches.IsEmpty())
    {
        return;
    }
    const MVulkanScenePipelines& Pipelines = Scene->GetPipelines();
    const VkDeviceSize Offset = 0;
    EScenePipeline Bound = EScenePipeline::Sprites;
    Pipelines.Bind(Commands, Bound);
    vkCmdBindVertexBuffers(Commands, 0, 1, &Slot.Vertices->Buffer, &Offset);
    vkCmdBindIndexBuffer(Commands, Slot.Indices->Buffer, 0, VK_INDEX_TYPE_UINT32);
    const int32 TargetWidth = static_cast<int32>(Target.Extent.width);
    const int32 TargetHeight = static_cast<int32>(Target.Extent.height);
    for (const FDrawBatch& Batch : Batches)
    {
        const bool bTiles = Batch.Tiles != IndexNone;
        if (const EScenePipeline Wanted = Batch.bLayers ? (bTiles ? EScenePipeline::TileLayers : EScenePipeline::SpriteLayers)
                : Batch.bNormals ? (bTiles ? EScenePipeline::TileNormals : EScenePipeline::SpriteNormals)
                : bTiles ? EScenePipeline::Tiles
                : Batch.bAdds ? EScenePipeline::AddedSprites : EScenePipeline::Sprites;
            Wanted != Bound)
        {
            Bound = Wanted;
            Pipelines.Bind(Commands, Bound);
        }
        const FVector2 Size = FVector2(LMathLibrary::Max(Batch.ViewportSize.X, 1.0f), LMathLibrary::Max(Batch.ViewportSize.Y, 1.0f));
        const VkViewport Viewport =
            VkViewport(Batch.ViewportPosition.X, Batch.ViewportPosition.Y, Size.X, Size.Y, 0.0f, 1.0f);
        vkCmdSetViewport(Commands, 0, 1, &Viewport);

        // Drawing stays inside the viewport and the target
        const int32 Left = LMathLibrary::Clamp(static_cast<int32>(Batch.ViewportPosition.X), 0, TargetWidth);
        const int32 Top = LMathLibrary::Clamp(static_cast<int32>(Batch.ViewportPosition.Y), 0, TargetHeight);
        const int32 Right = LMathLibrary::Clamp(static_cast<int32>(Batch.ViewportPosition.X + Size.X), Left, TargetWidth);
        const int32 Bottom = LMathLibrary::Clamp(static_cast<int32>(Batch.ViewportPosition.Y + Size.Y), Top, TargetHeight);
        const VkExtent2D Inside = VkExtent2D(static_cast<uint32>(Right - Left), static_cast<uint32>(Bottom - Top));
        const VkRect2D Scissor = VkRect2D(VkOffset2D(Left, Top), Inside);
        vkCmdSetScissor(Commands, 0, 1, &Scissor);

        const uint32 Light = Lights.IsValidIndex(Batch.FlatView) ? Lights[Batch.FlatView] : 0;
        if (bTiles)
        {
            Tiles->Record(Commands, *this, List, Batch.Tiles, Light, Current);
            continue;
        }
        FSpriteConstants Constants(Size);
        Constants.Light = Light;
        Pipelines.PushConstants(Commands, Constants);
        vkCmdDrawIndexed(Commands, Batch.IndexCount, 1, Batch.FirstIndex, 0, 0);
        CountDraws(1);
    }
}
