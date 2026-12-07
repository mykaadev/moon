#pragma once

#include "CoreMinimal.h"

#include <volk.h>

// How a graphics pipeline draws: its shaders, its vertex streams, how it blends and what it draws into
struct FGraphicsPipelineDesc final
{
    /** The SPIR-V of the shader file holding both entry points */
    TArrayView<const uint32> Spirv;

    /** The vertex shader's entry point */
    const char* Vertex = nullptr;

    /** The fragment shader's entry point; none for a pass that only writes depth */
    const char* Fragment = nullptr;

    /** The vertex streams read, one per binding */
    TArrayView<const VkVertexInputBindingDescription> Bindings;

    /** Where each vertex input is read from */
    TArrayView<const VkVertexInputAttributeDescription> Attributes;

    /** How the color is blended over the target */
    VkPipelineColorBlendAttachmentState Blend{};

    /** The color target's format; undefined for none */
    VkFormat Color = VK_FORMAT_UNDEFINED;

    /** The depth target's format; undefined for none */
    VkFormat Depth = VK_FORMAT_UNDEFINED;

    /** Tests and writes depth, nearer being larger */
    bool bDepthTest = false;

    /** Draws the triangles' edges only */
    bool bWire = false;

    /** Sets the culled faces and the front face's winding per draw */
    bool bDynamicFaces = false;

    /** The layout of what the shaders read */
    VkPipelineLayout Layout = VK_NULL_HANDLE;
};

// Makes Vulkan pipelines from SPIR-V, each named for tools and GPU debuggers, and starts the
// drawing into the images they draw into
//
//     const TResult<VkPipeline> Pipeline = FVulkanPipelines::CreateGraphics(Device, Desc, "Sprites");
//     FVulkanPipelines::BeginRendering(Commands, {{0, 0}, Target.Extent}, Target.View, VK_NULL_HANDLE,
//         VK_ATTACHMENT_LOAD_OP_LOAD);
class FVulkanPipelines final
{
public: // Functions
    FVulkanPipelines() = delete;

    /** The graphics pipeline that Desc describes, named Label */
    [[nodiscard]] static TResult<VkPipeline> CreateGraphics(
        const class MVulkanDevice& Device, const FGraphicsPipelineDesc& Desc, FStringView Label);

    /** The compute pipeline of Spirv's entry point Entry with Layout, named Label */
    [[nodiscard]] static TResult<VkPipeline> CreateCompute(const class MVulkanDevice& Device,
        TArrayView<const uint32> Spirv, const char* Entry, VkPipelineLayout Layout, FStringView Label);

    /** Starts drawing into Area of the color view Color and the depth view Depth, either VK_NULL_HANDLE for none;
     *  each loaded with Load, a cleared color set to Clear and a cleared depth to 0, the far plane */
    static void BeginRendering(VkCommandBuffer Commands, VkRect2D Area, VkImageView Color, VkImageView Depth,
        VkAttachmentLoadOp Load, const VkClearColorValue& Clear = {});

private:
    /** The shader module of Spirv; the caller destroys it */
    [[nodiscard]] static TResult<VkShaderModule> CreateModule(
        const class MVulkanDevice& Device, TArrayView<const uint32> Spirv, FStringView Label);

    /** Names Created as Label, or gives the error Result when Vulkan could not make it */
    [[nodiscard]] static TResult<VkPipeline> Finish(
        const class MVulkanDevice& Device, VkResult Result, VkPipeline Created, FStringView Label);
};
