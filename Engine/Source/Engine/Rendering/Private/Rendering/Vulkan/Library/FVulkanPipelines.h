#pragma once

#include "CoreMinimal.h"

#include <volk.h>

// The vertices a graphics pipeline reads
enum class EVertexInput : uint8
{
    None,     // The shader makes them
    Mesh,     // A mesh's whole vertex, from its stream of positions and the stream beside it
    Position, // Only a mesh vertex's position
    Sprite,   // A 2D vertex: position, texture point, color and texture
};

// How a graphics pipeline writes its color
enum class EBlend : uint8
{
    None,      // Replaces what is there
    Over,      // Premultiplied: adds the color over what is there, kept by one minus alpha
    Add,       // Adds the color to what is there
    AlphaOver, // Straight alpha: the color by its alpha over what is there, kept by one minus alpha
    AlphaAdd,  // Straight alpha: the color by its alpha added to what is there
    Max,       // Keeps the larger of the color and what is there, channel by channel
    Through,   // Adds the first color to what is there, kept by the shader's second one, channel by channel
};

// How one pipeline is made: its shader file and entry points, the vertices it reads, how it blends
// and what it draws into. A row with a compute entry is a compute pipeline
struct FPipelineDesc final
{
    /** The shader file's name, without extension, and its SPIR-V built into the program */
    const char* Shader = "";
    TArrayView<const uint32> Spirv;

    /** The entry points of a graphics pipeline; no fragment entry for depth only */
    const char* Vertex = "VertexMain";
    const char* Fragment = nullptr;

    /** The entry point of a compute pipeline */
    const char* Compute = nullptr;

    /** The vertices a graphics pipeline reads */
    EVertexInput Input = EVertexInput::None;

    /** What a graphics pipeline draws into; undefined for none */
    VkFormat Color = VK_FORMAT_UNDEFINED;
    VkFormat Depth = VK_FORMAT_UNDEFINED;

    /** How a graphics pipeline writes its color */
    EBlend Blend = EBlend::None;

    /** True to draw the edges of the triangles instead of filling them */
    bool bWire = false;

    /** False to draw every triangle over the depth target without testing or writing depth */
    bool bDepthTest = true;

    /** Its name in GPU debuggers */
    const char* Label = "";
};

// Makes Vulkan pipelines from SPIR-V, each named for tools and GPU debuggers, and starts the
// drawing into the images they draw into
//
//     const TResult<VkPipeline> Pipeline = FVulkanPipelines::Create(Device, Desc, Desc.Spirv, Layout);
//     FVulkanPipelines::BeginRendering(Commands, VkRect2D(VkOffset2D(0, 0), Target.Extent), Target.View,
//         VK_NULL_HANDLE, VK_ATTACHMENT_LOAD_OP_LOAD);
//     FVulkanPipelines::SetFullViewport(Commands, Target.Extent);
class FVulkanPipelines final
{
public: // Functions
    FVulkanPipelines() = delete;

    /** The pipeline that Desc describes, made from Spirv with Layout */
    [[nodiscard]] static TResult<VkPipeline> Create(const class MVulkanDevice& Device, const FPipelineDesc& Desc,
        TArrayView<const uint32> Spirv, VkPipelineLayout Layout);

    /** Starts drawing into Area of the color view Color and the depth view Depth, either VK_NULL_HANDLE for none;
     *  each loaded with Load, a cleared color set to Clear and a cleared depth to 0, the far plane */
    static void BeginRendering(VkCommandBuffer Commands, VkRect2D Area, VkImageView Color, VkImageView Depth,
        VkAttachmentLoadOp Load, const VkClearColorValue& Clear = VkClearColorValue());

    /** Draws into the whole of a target Size pixels large from now on */
    static void SetFullViewport(VkCommandBuffer Commands, VkExtent2D Size);

private:
    /** The graphics pipeline that Desc describes, made from Spirv with Layout */
    [[nodiscard]] static TResult<VkPipeline> CreateGraphics(const class MVulkanDevice& Device,
        const FPipelineDesc& Desc, TArrayView<const uint32> Spirv, VkPipelineLayout Layout);

    /** The compute pipeline that Desc describes, made from Spirv with Layout */
    [[nodiscard]] static TResult<VkPipeline> CreateCompute(const class MVulkanDevice& Device,
        const FPipelineDesc& Desc, TArrayView<const uint32> Spirv, VkPipelineLayout Layout);

    /** The vertices a pipeline with the input Input reads */
    [[nodiscard]] static VkPipelineVertexInputStateCreateInfo GetVertexInput(EVertexInput Input);

    /** The stage Stage of a pipeline: the entry point Entry of Module */
    [[nodiscard]] static VkPipelineShaderStageCreateInfo GetStage(
        VkShaderStageFlagBits Stage, VkShaderModule Module, const char* Entry);

    /** How Blend writes a color */
    [[nodiscard]] static VkPipelineColorBlendAttachmentState GetBlend(EBlend Blend);

    /** The shader module of Spirv; the caller destroys it */
    [[nodiscard]] static TResult<VkShaderModule> CreateModule(
        const class MVulkanDevice& Device, TArrayView<const uint32> Spirv, FStringView Label);

    /** Names Created as Label, or gives the error Result when Vulkan could not make it */
    [[nodiscard]] static TResult<VkPipeline> Finish(
        const class MVulkanDevice& Device, VkResult Result, VkPipeline Created, FStringView Label);

    /** A view of one target while drawing into it, cleared to Clear when Load clears */
    [[nodiscard]] static VkRenderingAttachmentInfo GetAttachment(
        VkImageView View, VkImageLayout Layout, VkAttachmentLoadOp Load, const VkClearValue& Clear);
};
