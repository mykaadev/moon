#include "Rendering/Vulkan/FVulkanBarriers.h"

#include <doctest/doctest.h>

TEST_CASE("Reading after reading in the same layout needs no barrier")
{
    CHECK_FALSE(FVulkanBarriers::Plan(EGpuUse::ShaderRead, EGpuUse::ShaderRead).bNeeded);
    CHECK_FALSE(FVulkanBarriers::Plan(EGpuUse::IndirectRead, EGpuUse::IndirectRead).bNeeded);
}

TEST_CASE("Reading a buffer one way after reading it another is no hazard")
{
    CHECK_FALSE(FVulkanBarriers::Plan(EGpuUse::IndirectRead, EGpuUse::ShaderRead).bHazard);
    CHECK_FALSE(FVulkanBarriers::Plan(EGpuUse::VertexRead, EGpuUse::ShaderRead).bHazard);
}

TEST_CASE("Sampling an image drawn into waits for the drawing and moves its layout")
{
    const FBarrierPlan Plan = FVulkanBarriers::Plan(EGpuUse::ColorTarget, EGpuUse::ShaderRead);
    CHECK(Plan.bNeeded);
    CHECK(Plan.bHazard);
    CHECK(Plan.SourceStages == VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT);
    CHECK((Plan.SourceAccess & VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT) != 0);
    CHECK((Plan.TargetStages & VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT) != 0);
    CHECK(Plan.OldLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    CHECK(Plan.NewLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

TEST_CASE("Draws that culling wrote wait for the compute shader at the indirect stage")
{
    const FBarrierPlan Plan = FVulkanBarriers::Plan(EGpuUse::ShaderWrite, EGpuUse::IndirectRead);
    CHECK(Plan.bHazard);
    CHECK(Plan.SourceStages == VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT);
    CHECK((Plan.SourceAccess & VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT) != 0);
    CHECK(Plan.TargetStages == VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT);
    CHECK(Plan.TargetAccess == VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT);
}

TEST_CASE("Writing after reading only waits for the reads, with no memory to make visible")
{
    const FBarrierPlan Plan = FVulkanBarriers::Plan(EGpuUse::ShaderRead, EGpuUse::ShaderWrite);
    CHECK(Plan.bHazard);
    CHECK(Plan.SourceAccess == VK_ACCESS_2_NONE);
    CHECK((Plan.SourceStages & VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT) != 0);
}

TEST_CASE("A first use starts from an undefined layout and waits for nothing")
{
    const FBarrierPlan Plan = FVulkanBarriers::Plan(EGpuUse::None, EGpuUse::DepthTarget);
    CHECK(Plan.bNeeded);
    CHECK(Plan.SourceStages == VK_PIPELINE_STAGE_2_NONE);
    CHECK(Plan.OldLayout == VK_IMAGE_LAYOUT_UNDEFINED);
    CHECK(Plan.NewLayout == VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
}

TEST_CASE("Drawing into a target twice orders the two drawings")
{
    const FBarrierPlan Plan = FVulkanBarriers::Plan(EGpuUse::DepthTarget, EGpuUse::DepthTarget);
    CHECK(Plan.bNeeded);
    CHECK(Plan.OldLayout == Plan.NewLayout);
    CHECK((Plan.SourceAccess & VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT) != 0);
}

TEST_CASE("What the GPU wrote for the CPU is made visible to the host")
{
    const FBarrierPlan Plan = FVulkanBarriers::Plan(EGpuUse::ShaderWrite, EGpuUse::HostRead);
    CHECK(Plan.bHazard);
    CHECK(Plan.TargetStages == VK_PIPELINE_STAGE_2_HOST_BIT);
    CHECK(Plan.TargetAccess == VK_ACCESS_2_HOST_READ_BIT);
}

TEST_CASE("Showing a copied window image waits for the copy and moves it to the present layout")
{
    const FBarrierPlan Plan = FVulkanBarriers::Plan(EGpuUse::TransferWrite, EGpuUse::Present);
    CHECK(Plan.bNeeded);
    CHECK(Plan.SourceStages == VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT);
    CHECK(Plan.SourceAccess == VK_ACCESS_2_TRANSFER_WRITE_BIT);
    CHECK(Plan.TargetStages == VK_PIPELINE_STAGE_2_NONE);
    CHECK(Plan.OldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    CHECK(Plan.NewLayout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
}
