#include "Rendering/Vulkan/MVulkanFrames.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Data/FPostProcessDesc.h"
#include "Rendering/RenderingTypes.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanPipelines.h"
#include "Rendering/Vulkan/MGpuZone.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanScene.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"

TResult<void> MVulkanFrames::AddPostProcess(const FPostProcessDesc& Desc)
{
    return Scene->AddPostProcess(Desc);
}

TResult<void> MVulkanFrames::ReloadShader(FStringView Name, TArrayView<const uint32> Spirv)
{
    return Scene->ReloadShader(Name, Spirv);
}

void MVulkanFrames::RecordPasses(VkCommandBuffer Commands, FFrameSlot& Slot, const FDrawList& List)
{
    // How many scenes each target has had this frame, by its serial
    TMap<uint64, int32> ScenesOfTarget;
    for (const FDrawPass& Pass : List.Passes)
    {
        if (Pass.Batches.IsEmpty() && !Pass.Clear.IsSet() && !Pass.Scene.IsSet())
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
            ViewKey = (TargetSerial << 8) | static_cast<uint64>(FMath::Min(Index, 255));
            ++Index;
            Scene->Record(Commands, *this, Pass.Scene.GetValue(), ViewKey, TargetSerial, FrameNumber);
        }
        RecordPass(Commands, Slot, Pass, Target, ViewKey);

        // A drawn target is ready to be read, by later passes or the UI
        if (Pass.Target != nullptr)
        {
            FVulkanBarriers::Use(Commands, FrameNumber, FGpuAccess(Target, EGpuUse::ShaderRead));
        }
    }
}

void MVulkanFrames::RecordPass(
    VkCommandBuffer Commands, FFrameSlot& Slot, const FDrawPass& Pass, FVulkanImage& Target, uint64 ViewKey)
{
    FVulkanBarriers::Use(Commands, FrameNumber, FGpuAccess(Target, EGpuUse::ColorTarget));
    const FColor Clear = Pass.Clear.IsSet() ? Pass.Clear.GetValue() : FColor::Black();
    VkClearColorValue ClearColor;
    ClearColor.float32[0] = Clear.R / 255.0f;
    ClearColor.float32[1] = Clear.G / 255.0f;
    ClearColor.float32[2] = Clear.B / 255.0f;
    ClearColor.float32[3] = Clear.A / 255.0f;
    Device.BeginLabel(Commands, Pass.Target != nullptr ? "Render target" : "Frame");
    FVulkanPipelines::BeginRendering(Commands, VkRect2D(VkOffset2D(0, 0), Target.Extent), Target.View, VK_NULL_HANDLE,
        Pass.Clear.IsSet() ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD, ClearColor);
    if (Pass.Scene.IsSet())
    {
        const MGpuZone Zone(*this, Commands, "GPU.Tonemap");
        Scene->Composite(Commands, *this, Pass.Scene.GetValue(), ViewKey);
    }
    RecordBatches(Commands, Slot, Pass, Target);

    // The scene's shapes on top come last, over the 2D drawing too
    if (Pass.Scene.IsSet())
    {
        Scene->DrawForeground(Commands, *this, Pass.Scene.GetValue(), ViewKey);
    }
    vkCmdEndRendering(Commands);
    Device.EndLabel(Commands);
}

void MVulkanFrames::RecordBatches(
    VkCommandBuffer Commands, FFrameSlot& Slot, const FDrawPass& Pass, const FVulkanImage& Target)
{
    const MVulkanScenePipelines& Pipelines = Scene->GetPipelines();
    const VkDeviceSize Offset = 0;
    EScenePipeline Bound = EScenePipeline::Sprites;
    Pipelines.Bind(Commands, Bound);
    vkCmdBindVertexBuffers(Commands, 0, 1, &Slot.Vertices->Buffer, &Offset);
    vkCmdBindIndexBuffer(Commands, Slot.Indices->Buffer, 0, VK_INDEX_TYPE_UINT32);
    const int32 TargetWidth = static_cast<int32>(Target.Extent.width);
    const int32 TargetHeight = static_cast<int32>(Target.Extent.height);
    for (const FDrawBatch& Batch : Pass.Batches)
    {
        if (const EScenePipeline Wanted = Batch.bLayers ? EScenePipeline::SpriteLayers : EScenePipeline::Sprites;
            Wanted != Bound)
        {
            Bound = Wanted;
            Pipelines.Bind(Commands, Bound);
        }
        const FVector2 Size = FVector2(FMath::Max(Batch.ViewportSize.X, 1.0f), FMath::Max(Batch.ViewportSize.Y, 1.0f));
        const VkViewport Viewport =
            VkViewport(Batch.ViewportPosition.X, Batch.ViewportPosition.Y, Size.X, Size.Y, 0.0f, 1.0f);
        vkCmdSetViewport(Commands, 0, 1, &Viewport);

        // Drawing stays inside the viewport and the target
        const int32 Left = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.X), 0, TargetWidth);
        const int32 Top = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.Y), 0, TargetHeight);
        const int32 Right = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.X + Size.X), Left, TargetWidth);
        const int32 Bottom = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.Y + Size.Y), Top, TargetHeight);
        const VkExtent2D Inside = VkExtent2D(static_cast<uint32>(Right - Left), static_cast<uint32>(Bottom - Top));
        const VkRect2D Scissor = VkRect2D(VkOffset2D(Left, Top), Inside);
        vkCmdSetScissor(Commands, 0, 1, &Scissor);

        FSpriteConstants Constants;
        Constants.Scale = FVector2(2.0f / Size.X, 2.0f / Size.Y);
        Constants.Offset = FVector2(-1.0f, -1.0f);
        Pipelines.PushConstants(Commands, Constants);
        vkCmdDrawIndexed(Commands, Batch.IndexCount, 1, Batch.FirstIndex, 0, 0);
        CountDraws(1);
    }
}
