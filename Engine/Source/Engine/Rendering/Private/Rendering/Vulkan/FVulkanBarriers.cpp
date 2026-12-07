#include "Rendering/Vulkan/FVulkanBarriers.h"

#include "Rendering/Vulkan/MVulkanDevice.h"

FBarrierPlan FVulkanBarriers::Plan(EGpuUse Before, EGpuUse After)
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

void FVulkanBarriers::Use(VkCommandBuffer Commands, uint64 Frame, TArrayView<const FGpuAccess> Accesses)
{
    static constexpr int32 MaxImages = 16;
    VkImageMemoryBarrier2 Images[MaxImages];
    int32 ImageCount = 0;
    VkMemoryBarrier2 Memory{.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
    for (const FGpuAccess& Access : Accesses)
    {
        EGpuUse& LastUse = Access.Image != nullptr ? Access.Image->LastUse : Access.Buffer->LastUse;
        uint64& UseFrame = Access.Image != nullptr ? Access.Image->UseFrame : Access.Buffer->UseFrame;
        FBarrierPlan Plan = FVulkanBarriers::Plan(LastUse, Access.Use);

        // A use in an earlier frame may come from work this frame did not record, so it waits for all earlier work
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
    const VkDependencyInfo Dependency{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .memoryBarrierCount = bMemory ? 1u : 0u,
        .pMemoryBarriers = &Memory,
        .imageMemoryBarrierCount = static_cast<uint32>(ImageCount),
        .pImageMemoryBarriers = Images,
    };
    vkCmdPipelineBarrier2(Commands, &Dependency);
}

void FVulkanBarriers::UseUntracked(VkCommandBuffer Commands, VkImage Image, EGpuUse Before, EGpuUse After)
{
    FBarrierPlan Plan = FVulkanBarriers::Plan(Before, After);
    if (Before == EGpuUse::None)
    {
        Plan.SourceStages = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    }
    const VkImageMemoryBarrier2 Barrier = MakeImageBarrier(Plan, Image, VK_IMAGE_ASPECT_COLOR_BIT);
    const VkDependencyInfo Dependency{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &Barrier};
    vkCmdPipelineBarrier2(Commands, &Dependency);
}

VkImageMemoryBarrier2 FVulkanBarriers::MakeImageBarrier(
    const FBarrierPlan& Plan, VkImage Image, VkImageAspectFlags Aspect)
{
    return VkImageMemoryBarrier2{
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = Plan.SourceStages,
        .srcAccessMask = Plan.SourceAccess,
        .dstStageMask = Plan.TargetStages,
        .dstAccessMask = Plan.TargetAccess,
        .oldLayout = Plan.OldLayout,
        .newLayout = Plan.NewLayout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = Image,
        .subresourceRange = {Aspect, 0, VK_REMAINING_MIP_LEVELS, 0, VK_REMAINING_ARRAY_LAYERS},
    };
}

FVulkanBarriers::FUseInfo FVulkanBarriers::Describe(EGpuUse Use)
{
    static constexpr VkPipelineStageFlags2 Shaders = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT
        | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    static constexpr VkPipelineStageFlags2 DepthTests =
        VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    switch (Use)
    {
    case EGpuUse::None:
        return {};
    case EGpuUse::ShaderRead:
        return {.Stages = Shaders,
            .Access = VK_ACCESS_2_SHADER_READ_BIT,
            .Layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            .bWrites = false};
    case EGpuUse::ShaderWrite:
        return {.Stages = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
            .Access = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
            .Layout = VK_IMAGE_LAYOUT_GENERAL,
            .bWrites = true};
    case EGpuUse::IndirectRead:
        return {.Stages = VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT,
            .Access = VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT,
            .Layout = VK_IMAGE_LAYOUT_UNDEFINED,
            .bWrites = false};
    case EGpuUse::VertexRead:
        return {.Stages = VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT,
            .Access = VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_2_INDEX_READ_BIT,
            .Layout = VK_IMAGE_LAYOUT_UNDEFINED,
            .bWrites = false};
    case EGpuUse::ColorTarget:
        return {.Stages = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
            .Access = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
            .Layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .bWrites = true};
    case EGpuUse::DepthTarget:
        return {.Stages = DepthTests,
            .Access = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
            .Layout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
            .bWrites = true};
    case EGpuUse::TransferRead:
        return {.Stages = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
            .Access = VK_ACCESS_2_TRANSFER_READ_BIT,
            .Layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            .bWrites = false};
    case EGpuUse::TransferWrite:
        return {.Stages = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
            .Access = VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .Layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            .bWrites = true};
    case EGpuUse::HostRead:
        return {.Stages = VK_PIPELINE_STAGE_2_HOST_BIT,
            .Access = VK_ACCESS_2_HOST_READ_BIT,
            .Layout = VK_IMAGE_LAYOUT_GENERAL,
            .bWrites = false};
    case EGpuUse::Present:
        // The window's semaphores order what follows
        return {.Stages = VK_PIPELINE_STAGE_2_NONE,
            .Access = VK_ACCESS_2_NONE,
            .Layout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
            .bWrites = false};
    }
    return {};
}
