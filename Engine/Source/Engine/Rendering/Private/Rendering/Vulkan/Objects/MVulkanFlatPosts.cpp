#include "Rendering/Vulkan/Objects/MVulkanFlatPosts.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Objects/MVulkanFramePipelines.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

MVulkanFlatPosts::MVulkanFlatPosts(MVulkanDevice& InDevice)
    : First(InDevice, MVulkanFrames::ColorFormat, "Post process of a 2D scene", VK_IMAGE_USAGE_TRANSFER_DST_BIT)
    , Second(InDevice, MVulkanFrames::ColorFormat, "Post process of a 2D scene")
{
}

void MVulkanFlatPosts::Record(
    VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawOver& Over, FVulkanImage& Target, uint64 Key, uint64 Frame)
{
    // The part of the viewport that lies on the target
    const int32 Left = LMathLibrary::Clamp(static_cast<int32>(Over.ViewportPosition.X), 0, static_cast<int32>(Target.Extent.width));
    const int32 Top = LMathLibrary::Clamp(static_cast<int32>(Over.ViewportPosition.Y), 0, static_cast<int32>(Target.Extent.height));
    const int32 Right = LMathLibrary::Clamp(static_cast<int32>(Over.ViewportPosition.X + Over.ViewportSize.X), Left, static_cast<int32>(Target.Extent.width));
    const int32 Bottom = LMathLibrary::Clamp(static_cast<int32>(Over.ViewportPosition.Y + Over.ViewportSize.Y), Top, static_cast<int32>(Target.Extent.height));
    if (Right == Left || Bottom == Top)
    {
        return;
    }
    const MGpuZone Zone(Frames, Commands, "GPU.PostProcess");
    const VkExtent2D Size = VkExtent2D(static_cast<uint32>(Right - Left), static_cast<uint32>(Bottom - Top));
    FVulkanImage* Source = &First.Take(Key, Size, Frame);
    FVulkanImage* Drawn = &Second.Take(Key, Size, Frame);

    // The picture so far
    const VkRect2D Part = VkRect2D(VkOffset2D(Left, Top), Size);
    Copy(Commands, Target, Part, *Source, VkOffset2D(0, 0), Frame);

    // Each post process over the picture of the one before, and the last picture over the target
    const MVulkanFramePipelines& Pipelines = Frames.GetPipelines();
    FPostProcessConstants Constants;
    Constants.Input.Frame = static_cast<uint32>(Frame);
    Constants.Input.Size = FVector2(static_cast<float>(Size.width), static_cast<float>(Size.height));
    for (const FPostProcessRun& Run : Over.Runs)
    {
        if (Run.Pass < 0 || Run.Pass >= Pipelines.GetPostProcessCount())
        {
            continue;
        }
        const FGpuAccess Used[] = {FGpuAccess(*Source, EGpuUse::ShaderRead), FGpuAccess(*Drawn, EGpuUse::ColorTarget)};
        LVulkanBarriersLibrary::Use(Commands, Frame, Used);
        LVulkanPipelinesLibrary::BeginRendering(
            Commands, VkRect2D(VkOffset2D(0, 0), Size), Drawn->View, VK_NULL_HANDLE, VK_ATTACHMENT_LOAD_OP_DONT_CARE);
        LVulkanPipelinesLibrary::SetFullViewport(Commands, Size);
        Pipelines.BindPostProcess(Commands, Run.Pass);
        Constants.Input.Texture = Source->TextureIndex;
        Constants.Parameters = Run.Parameters;
        Pipelines.PushConstants(Commands, Constants);
        vkCmdDraw(Commands, 3, 1, 0, 0);
        Frames.CountDraws(1);
        vkCmdEndRendering(Commands);
        Swap(Source, Drawn);
    }
    const FGpuAccess Shown[] = {FGpuAccess(*Source, EGpuUse::ShaderRead), FGpuAccess(Target, EGpuUse::ColorTarget)};
    LVulkanBarriersLibrary::Use(Commands, Frame, Shown);
    LVulkanPipelinesLibrary::BeginRendering(Commands, Part, Target.View, VK_NULL_HANDLE, VK_ATTACHMENT_LOAD_OP_LOAD);
    const VkViewport Viewport = VkViewport(static_cast<float>(Left), static_cast<float>(Top), Constants.Input.Size.X, Constants.Input.Size.Y, 0.0f, 1.0f);
    vkCmdSetViewport(Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Commands, 0, 1, &Part);
    Pipelines.Bind(Commands, EFramePipeline::PostComposite);
    Constants.Input.Texture = Source->TextureIndex;
    Pipelines.PushConstants(Commands, Constants.Input);
    vkCmdDraw(Commands, 3, 1, 0, 0);
    Frames.CountDraws(1);
    vkCmdEndRendering(Commands);
}

uint32 MVulkanFlatPosts::Keep(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawOver& Over, FVulkanImage& Target, uint64 Key, uint64 Frame)
{
    const int32 Width = static_cast<int32>(Target.Extent.width);
    const int32 Height = static_cast<int32>(Target.Extent.height);
    const int32 Left = LMathLibrary::Clamp(static_cast<int32>(Over.ViewportPosition.X + Over.Min.X), 0, Width);
    const int32 Top = LMathLibrary::Clamp(static_cast<int32>(Over.ViewportPosition.Y + Over.Min.Y), 0, Height);
    const int32 Right = LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Ceil(Over.ViewportPosition.X + Over.Max.X)), Left, Width);
    const int32 Bottom = LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Ceil(Over.ViewportPosition.Y + Over.Max.Y)), Top, Height);
    FVulkanImage& Kept = First.Take(Key, Target.Extent, Frame);
    if (Right > Left && Bottom > Top)
    {
        const MGpuZone Zone(Frames, Commands, "GPU.PictureBehind");
        const VkExtent2D Size = VkExtent2D(static_cast<uint32>(Right - Left), static_cast<uint32>(Bottom - Top));
        Copy(Commands, Target, VkRect2D(VkOffset2D(Left, Top), Size), Kept, VkOffset2D(Left, Top), Frame);
    }
    const FGpuAccess Shown[] = {FGpuAccess(Kept, EGpuUse::ShaderRead), FGpuAccess(Target, EGpuUse::ColorTarget)};
    LVulkanBarriersLibrary::Use(Commands, Frame, Shown);
    return Kept.TextureIndex;
}

void MVulkanFlatPosts::Copy(
    VkCommandBuffer Commands, FVulkanImage& Target, const VkRect2D& Part, FVulkanImage& Copy, VkOffset2D To, uint64 Frame)
{
    const FGpuAccess Copied[] = {FGpuAccess(Target, EGpuUse::TransferRead), FGpuAccess(Copy, EGpuUse::TransferWrite)};
    LVulkanBarriersLibrary::Use(Commands, Frame, Copied);
    VkImageCopy Region;
    Region.srcSubresource = VkImageSubresourceLayers(VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1);
    Region.srcOffset = VkOffset3D(Part.offset.x, Part.offset.y, 0);
    Region.dstSubresource = Region.srcSubresource;
    Region.dstOffset = VkOffset3D(To.x, To.y, 0);
    Region.extent = VkExtent3D(Part.extent.width, Part.extent.height, 1);
    vkCmdCopyImage(Commands, Target.Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, Copy.Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &Region);
}

void MVulkanFlatPosts::ReleaseUnused(uint64 Frame)
{
    First.ReleaseUnused(Frame);
    Second.ReleaseUnused(Frame);
}
