#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"

#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

FBarrierPlan LVulkanBarriersLibrary::Plan(EGpuUse Before, EGpuUse After)
{
    const FUseInfo From = Describe(Before);
    const FUseInfo To = Describe(After);
    FBarrierPlan Result;
    Result.bHazard = From.bWrites || To.bWrites;
    Result.bNeeded = Result.bHazard || From.Layout != To.Layout;
    Result.SourceStages = From.Stages;
    Result.SourceAccess = From.bWrites ? From.Access : VK_ACCESS_2_NONE;
    Result.TargetStages = To.Stages;
    Result.TargetAccess = To.Access;
    Result.OldLayout = From.Layout;
    Result.NewLayout = To.Layout;
    return Result;
}

void LVulkanBarriersLibrary::Use(VkCommandBuffer Commands, uint64 Frame, TArrayView<const FGpuAccess> Accesses)
{
    static constexpr int32 MaxImages = 16;
    VkImageMemoryBarrier2 Images[MaxImages];
    int32 ImageCount = 0;
    VkMemoryBarrier2 Memory;
    Memory.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    for (const FGpuAccess& Access : Accesses)
    {
        EGpuUse& LastUse = Access.Image != nullptr ? Access.Image->LastUse : Access.Buffer->LastUse;
        uint64& UseFrame = Access.Image != nullptr ? Access.Image->UseFrame : Access.Buffer->UseFrame;
        FBarrierPlan Plan = LVulkanBarriersLibrary::Plan(LastUse, Access.Use);

        // A use in an earlier frame waits for all earlier work
        if (LastUse != EGpuUse::None && UseFrame != Frame)
        {
            Plan.SourceStages = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
            Plan.SourceAccess = Plan.bHazard ? VK_ACCESS_2_MEMORY_WRITE_BIT : VK_ACCESS_2_NONE;
        }
        LastUse = Access.Use;
        UseFrame = Frame;
        if (Access.Image != nullptr && Plan.bNeeded)
        {
            ENGINE_CHECKF(ImageCount < MaxImages, "A pass uses more than {} images.", MaxImages);
            Images[ImageCount++] =
                MakeImageBarrier(Plan, Access.Image->Image, MVulkanDevice::GetAspect(Access.Image->Format));
        }
        else if (Access.Buffer != nullptr && Plan.bHazard)
        {
            // Buffers have no layout: their orders fold into one memory barrier
            Memory.srcStageMask |= Plan.SourceStages;
            Memory.srcAccessMask |= Plan.SourceAccess;
            Memory.dstStageMask |= Plan.TargetStages;
            Memory.dstAccessMask |= Plan.TargetAccess;
        }
    }
    const bool bMemory = Memory.dstStageMask != VK_PIPELINE_STAGE_2_NONE;
    if (ImageCount == 0 && !bMemory)
    {
        return;
    }
    Record(Commands, TArrayView<const VkMemoryBarrier2>(&Memory, bMemory ? 1 : 0),
        TArrayView<const VkImageMemoryBarrier2>(Images, ImageCount));
}

void LVulkanBarriersLibrary::Use(VkCommandBuffer Commands, uint64 Frame, const FGpuAccess& Access)
{
    Use(Commands, Frame, TArrayView<const FGpuAccess>(&Access, 1));
}

void LVulkanBarriersLibrary::UseUntracked(VkCommandBuffer Commands, VkImage Image, EGpuUse Before, EGpuUse After)
{
    FBarrierPlan Plan = LVulkanBarriersLibrary::Plan(Before, After);
    if (Before == EGpuUse::None)
    {
        Plan.SourceStages = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    }
    const VkImageMemoryBarrier2 Barrier = MakeImageBarrier(Plan, Image, VK_IMAGE_ASPECT_COLOR_BIT);
    Record(Commands, TArrayView<const VkMemoryBarrier2>(), TArrayView<const VkImageMemoryBarrier2>(&Barrier, 1));
}

void LVulkanBarriersLibrary::UseLevel(VkCommandBuffer Commands, VkImage Image, uint32 Level, EGpuUse Before, EGpuUse After)
{
    VkImageMemoryBarrier2 Barrier = MakeImageBarrier(Plan(Before, After), Image, VK_IMAGE_ASPECT_COLOR_BIT);
    Barrier.subresourceRange.baseMipLevel = Level;
    Barrier.subresourceRange.levelCount = 1;
    Record(Commands, TArrayView<const VkMemoryBarrier2>(), TArrayView<const VkImageMemoryBarrier2>(&Barrier, 1));
}

void LVulkanBarriersLibrary::Record(VkCommandBuffer Commands, TArrayView<const VkMemoryBarrier2> Memory,
    TArrayView<const VkImageMemoryBarrier2> Images)
{
    VkDependencyInfo Dependency;
    Dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    Dependency.memoryBarrierCount = static_cast<uint32>(Memory.Num());
    Dependency.pMemoryBarriers = Memory.GetData();
    Dependency.imageMemoryBarrierCount = static_cast<uint32>(Images.Num());
    Dependency.pImageMemoryBarriers = Images.GetData();
    vkCmdPipelineBarrier2(Commands, &Dependency);
}

VkImageMemoryBarrier2 LVulkanBarriersLibrary::MakeImageBarrier(
    const FBarrierPlan& Plan, VkImage Image, VkImageAspectFlags Aspect)
{
    VkImageMemoryBarrier2 Barrier = VkImageMemoryBarrier2();
    Barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    Barrier.srcStageMask = Plan.SourceStages;
    Barrier.srcAccessMask = Plan.SourceAccess;
    Barrier.dstStageMask = Plan.TargetStages;
    Barrier.dstAccessMask = Plan.TargetAccess;
    Barrier.oldLayout = Plan.OldLayout;
    Barrier.newLayout = Plan.NewLayout;
    Barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    Barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    Barrier.image = Image;
    Barrier.subresourceRange.aspectMask = Aspect;
    Barrier.subresourceRange.levelCount = VK_REMAINING_MIP_LEVELS;
    Barrier.subresourceRange.layerCount = VK_REMAINING_ARRAY_LAYERS;
    return Barrier;
}

LVulkanBarriersLibrary::FUseInfo LVulkanBarriersLibrary::Describe(EGpuUse Use)
{
    static constexpr VkPipelineStageFlags2 Shaders = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT
        | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    static constexpr VkPipelineStageFlags2 DepthTests =
        VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    switch (Use)
    {
    case EGpuUse::None:
        return FUseInfo();
    case EGpuUse::ShaderRead:
        return FUseInfo(Shaders, VK_ACCESS_2_SHADER_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, false);
    case EGpuUse::ShaderWrite:
        return FUseInfo(VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
            VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
            VK_IMAGE_LAYOUT_GENERAL, true);
    case EGpuUse::IndirectRead:
        return FUseInfo(VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT, VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT,
            VK_IMAGE_LAYOUT_UNDEFINED, false);
    case EGpuUse::VertexRead:
        return FUseInfo(VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT | Shaders,
            VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_2_INDEX_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT,
            VK_IMAGE_LAYOUT_UNDEFINED, false);
    case EGpuUse::ColorTarget:
        return FUseInfo(VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, true);
    case EGpuUse::DepthTarget:
        return FUseInfo(DepthTests,
            VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
            VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, true);
    case EGpuUse::TransferRead:
        return FUseInfo(VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT,
            VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, false);
    case EGpuUse::TransferWrite:
        return FUseInfo(VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, true);
    case EGpuUse::HostRead:
        return FUseInfo(VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_HOST_READ_BIT, VK_IMAGE_LAYOUT_GENERAL, false);
    case EGpuUse::Present:
        // The window's semaphores order what follows
        return FUseInfo(VK_PIPELINE_STAGE_2_NONE, VK_ACCESS_2_NONE, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, false);
    }
    return FUseInfo();
}
