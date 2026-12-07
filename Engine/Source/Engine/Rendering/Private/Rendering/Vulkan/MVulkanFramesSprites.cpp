#include "Rendering/Vulkan/MVulkanFrames.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/RenderingTypes.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanPipelines.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanScene.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"

TResult<void> MVulkanFrames::ReloadShader(FStringView Name, TArrayView<const uint32> Spirv)
{
    return Scene->ReloadShader(Name, Spirv);
}

void MVulkanFrames::RecordPasses(VkCommandBuffer Commands, FFrameSlot& Slot, const FDrawList& List)
{
    // How many scenes each target has had this frame, by its serial: a view is named by its target and its order there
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
            const FGpuAccess Read[] = {{.Image = &Target, .Use = EGpuUse::ShaderRead}};
            FVulkanBarriers::Use(Commands, FrameNumber, Read);
        }
    }
}

void MVulkanFrames::RecordPass(
    VkCommandBuffer Commands, FFrameSlot& Slot, const FDrawPass& Pass, FVulkanImage& Target, uint64 ViewKey)
{
    const FGpuAccess Drawn[] = {{.Image = &Target, .Use = EGpuUse::ColorTarget}};
    FVulkanBarriers::Use(Commands, FrameNumber, Drawn);
    const FColor Clear = Pass.Clear.IsSet() ? Pass.Clear.GetValue() : FColor::Black();
    Device.BeginLabel(Commands, Pass.Target != nullptr ? "Render target" : "Frame");
    FVulkanPipelines::BeginRendering(Commands, {{0, 0}, Target.Extent}, Target.View, VK_NULL_HANDLE,
        Pass.Clear.IsSet() ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
        {.float32 = {Clear.R / 255.0f, Clear.G / 255.0f, Clear.B / 255.0f, Clear.A / 255.0f}});
    if (Pass.Scene.IsSet())
    {
        BeginZone(Commands, "GPU.Tonemap");
        Scene->Composite(Commands, *this, Pass.Scene.GetValue(), ViewKey);
        EndZone(Commands);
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
    static_assert(MVulkanScenePipelines::FitPushConstants<FSpriteConstants>);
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
        const FVector2 Size{FMath::Max(Batch.ViewportSize.X, 1.0f), FMath::Max(Batch.ViewportSize.Y, 1.0f)};
        const VkViewport Viewport{Batch.ViewportPosition.X, Batch.ViewportPosition.Y, Size.X, Size.Y, 0.0f, 1.0f};
        vkCmdSetViewport(Commands, 0, 1, &Viewport);

        // Drawing stays inside the viewport and the target
        const int32 Left = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.X), 0, TargetWidth);
        const int32 Top = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.Y), 0, TargetHeight);
        const int32 Right = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.X + Size.X), Left, TargetWidth);
        const int32 Bottom = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.Y + Size.Y), Top, TargetHeight);
        const VkRect2D Scissor{{Left, Top}, {static_cast<uint32>(Right - Left), static_cast<uint32>(Bottom - Top)}};
        vkCmdSetScissor(Commands, 0, 1, &Scissor);

        const FSpriteConstants Constants{.Scale = {2.0f / Size.X, 2.0f / Size.Y}, .Offset = {-1.0f, -1.0f}};
        Pipelines.PushConstants(Commands, &Constants, sizeof(Constants));
        vkCmdDrawIndexed(Commands, Batch.IndexCount, 1, Batch.FirstIndex, 0, 0);
        CountDraws(1);
    }
}
