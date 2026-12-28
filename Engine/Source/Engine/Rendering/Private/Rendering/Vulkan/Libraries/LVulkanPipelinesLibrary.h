#pragma once

#include "Core/CoreMinimal.h"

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

// How one pipeline is made; a row with a compute entry is a compute pipeline
struct FPipelineDesc final
{
    /** The shader file's name, without extension, and its SPIR-V built into the program */
    const char* Shader = "";
    TArrayView<const uint32> Spirv;

    /** The SPIR-V of its vertex entry when that is in another shader; else empty */
    TArrayView<const uint32> VertexSpirv;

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

    /** The format of a second color target, which is never blended; undefined for none */
    VkFormat Second = VK_FORMAT_UNDEFINED;

    /** How a graphics pipeline writes its color */
    EBlend Blend = EBlend::None;

    /** True when which faces are drawn is set as it draws; else both sides are */
    bool bSetsFaces = false;

    /** True to draw the edges of the triangles instead of filling them */
    bool bWire = false;

    /** True when each corner after the second makes a triangle with the two before it */
    bool bStrip = false;

    /** False to draw every triangle over the depth target without testing or writing depth */
    bool bDepthTest = true;

    /** False to test depth without writing it, for glass */
    bool bWritesDepth = true;

    /** True to write depth whatever is there */
    bool bReplaceDepth = false;

    /** True when its shader asks for the wind, so a second pipeline is made for views with something that sways */
    bool bAsksWind = false;

    /** True to make that second one */
    bool bWindBlows = false;

    /** True for a view that shows materials made of nodes, whose pixels are worked out before */
    bool bHasGraphs = false;

    /** True for the shader of such a material in a view that shows something else than the lit scene */
    bool bShowsView = false;

    /** Its name in GPU debuggers */
    const char* Label = "";
};

// Makes Vulkan pipelines from SPIR-V, each named for tools, and starts drawing into images
class LVulkanPipelinesLibrary final
{
public: // Functions
    LVulkanPipelinesLibrary() = delete;

    /** The pipeline that Desc describes, made from Spirv with Layout */
    [[nodiscard]] static TResult<VkPipeline> Create(const class MVulkanDevice& Device, const FPipelineDesc& Desc,
        TArrayView<const uint32> Spirv, VkPipelineLayout Layout);

    /** Starts drawing into Area of Color, Depth and Second, a second color; VK_NULL_HANDLE for none */
    static void BeginRendering(VkCommandBuffer Commands, VkRect2D Area, VkImageView Color, VkImageView Depth,
        VkAttachmentLoadOp Load, const VkClearColorValue& Clear = VkClearColorValue(),
        VkImageView Second = VK_NULL_HANDLE);

    /** Draws into the whole of a target Size pixels large from now on */
    static void SetFullViewport(VkCommandBuffer Commands, VkExtent2D Size);

private: // Types
    // What the shaders of one pipeline take as constants, by the number that each has in them
    struct FShaderConstants final
    {
        /** What Desc asks for */
        explicit FShaderConstants(const FPipelineDesc& Desc)
            : Values {Desc.bWindBlows ? VK_TRUE : VK_FALSE, Desc.bHasGraphs ? VK_TRUE : VK_FALSE, Desc.bShowsView ? VK_TRUE : VK_FALSE}
        {
            for (uint32 Index = 0; Index < Count; ++Index)
            {
                Entries[Index] = VkSpecializationMapEntry(Index, Index * static_cast<uint32>(sizeof(VkBool32)), sizeof(VkBool32));
            }
            Info = VkSpecializationInfo(Count, Entries, sizeof(Values), Values);
        }

        FShaderConstants(const FShaderConstants&) = delete;
        FShaderConstants& operator=(const FShaderConstants&) = delete;

        /** How many there are */
        static constexpr uint32 Count = 3;

        /** Whether the wind blows, whether graphs show, and whether the view shows something else than the lit scene */
        VkBool32 Values[Count];

        /** Where each is among them */
        VkSpecializationMapEntry Entries[Count];

        /** Both, as Vulkan takes them */
        VkSpecializationInfo Info;
    };

private: // Functions
    /** The graphics pipeline that Desc describes, made from Spirv with Layout */
    [[nodiscard]] static TResult<VkPipeline> CreateGraphics(const class MVulkanDevice& Device,
        const FPipelineDesc& Desc, TArrayView<const uint32> Spirv, VkPipelineLayout Layout);

    /** The compute pipeline that Desc describes, made from Spirv with Layout */
    [[nodiscard]] static TResult<VkPipeline> CreateCompute(const class MVulkanDevice& Device,
        const FPipelineDesc& Desc, TArrayView<const uint32> Spirv, VkPipelineLayout Layout);

    /** The vertices a pipeline with the input Input reads */
    [[nodiscard]] static VkPipelineVertexInputStateCreateInfo GetVertexInput(EVertexInput Input);

    /** The stage Stage of a pipeline: the entry point Entry of Module, with what Constants says, which outlives it */
    [[nodiscard]] static VkPipelineShaderStageCreateInfo GetStage(
        VkShaderStageFlagBits Stage, VkShaderModule Module, const char* Entry, const VkSpecializationInfo& Constants);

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
