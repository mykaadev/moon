#pragma once

#include "CoreMinimal.h"

#include <volk.h>

/** The 3D scene's pipelines */
enum class EScenePipeline : uint8
{
    /** Lit meshes, and lit meshes that cut out pixels by their texture */
    Mesh,
    MaskedMesh,

    /** Shadow casters by their positions alone, and casters that cut out pixels by their texture */
    Shadow,
    MaskedShadow,

    /** Meshes in a debug view mode, their edges, and their layers added up */
    MeshDebug,
    MeshWire,
    MeshComplexity,

    /** The scene's light tonemapped over the target */
    Tonemap,

    /** The bloom chain's steps down and up */
    Downsample,
    Upsample,

    /** Culling, the depth pyramid, the exposure measure and the light probe, in compute */
    Cull,
    Hzb,
    Exposure,
    Probe,

    /** Lines, points and billboards over the scene */
    Shapes,

    /** How many pipelines there are; not a pipeline */
    Count,
};

// The 3D scene's pipelines and the layout they share: the texture array, and push constants for
// every stage. Each pipeline is made from a shader built into the program, and made again when
// that shader is reloaded
//
//     Pipelines.Bind(Commands, EScenePipeline::Tonemap);
//     Pipelines.PushConstants(Commands, &Constants, sizeof(Constants));
//     vkCmdDraw(Commands, 3, 1, 0, 0);
class MVulkanScenePipelines final
{
public: // Functions
    /** Every pipeline, made for Device */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanScenePipelines>> Create(class MVulkanDevice& InDevice);

    /** Destroys the pipelines and their layout; the GPU must be done with them */
    ~MVulkanScenePipelines();

    MVulkanScenePipelines(const MVulkanScenePipelines&) = delete;
    MVulkanScenePipelines& operator=(const MVulkanScenePipelines&) = delete;

    /** Binds Pipeline with the texture array, for drawing or for compute */
    void Bind(VkCommandBuffer Commands, EScenePipeline Pipeline) const;

    /** Gives the bound pipeline the Bytes of Constants */
    void PushConstants(VkCommandBuffer Commands, const void* Constants, uint32 Bytes) const;

    /** Uses the shader Name for every pipeline made from it, from now on; waits for the GPU first. On an error the old
     *  ones stay. An error too when no pipeline uses Name */
    TResult<void> Reload(FStringView Name, TArrayView<const uint32> Spirv);

    /** The format of the image of scene light */
    static constexpr VkFormat LightFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

    /** The format of depth: 1 at the near plane, toward 0 far away. Shadow maps use it too, 1 nearest the sun */
    static constexpr VkFormat DepthFormat = VK_FORMAT_D32_SFLOAT;

private: // Types
    /** The vertices a graphics pipeline reads */
    enum class EVertexInput : uint8
    {
        /** None: the shader makes them */
        None,

        /** A mesh's whole vertex */
        Mesh,

        /** Only a mesh vertex's position */
        Position,
    };

    /** How a graphics pipeline writes its color */
    enum class EBlend : uint8
    {
        /** Replaces what is there */
        None,

        /** Premultiplied: adds the color over what is there, kept by one minus alpha */
        Over,

        /** Adds the color to what is there */
        Add,
    };

    /** How one pipeline is made, and the pipeline itself */
    struct FPipeline final
    {
        /** The pipeline, made again when its shader is reloaded */
        VkPipeline Handle = VK_NULL_HANDLE;

        /** Its shader file's name, without extension */
        const char* Shader = "";

        /** The entry points of a graphics pipeline; no fragment entry for depth only */
        const char* Vertex = nullptr;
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

private: // Functions
    /** Constructor */
    explicit MVulkanScenePipelines(class MVulkanDevice& InDevice);

    /** Creates the layout, describes every pipeline and makes them from the shaders built in */
    TResult<void> CreateAll();

    /** The pipeline that Pipeline describes, from the shader Spirv */
    [[nodiscard]] TResult<VkPipeline> CreatePipeline(const FPipeline& Pipeline, TArrayView<const uint32> Spirv) const;

    /** The graphics pipeline that Pipeline describes, from the shader Module */
    [[nodiscard]] VkResult CreateGraphicsPipeline(
        const FPipeline& Pipeline, VkShaderModule Module, VkPipeline& OutPipeline) const;

    /** How Pipeline is described */
    [[nodiscard]] FPipeline& Get(EScenePipeline Pipeline) { return Pipelines[static_cast<int32>(Pipeline)]; }
    [[nodiscard]] const FPipeline& Get(EScenePipeline Pipeline) const
    {
        return Pipelines[static_cast<int32>(Pipeline)];
    }

private: // Variables
    /** The bytes of push constants the layout takes */
    static constexpr uint32 PushConstantBytes = 128;

    /** The stages that read push constants */
    static constexpr VkShaderStageFlags PushStages =
        VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;

    /** The device */
    class MVulkanDevice& Device;

    /** The layout every pipeline shares */
    VkPipelineLayout Layout = VK_NULL_HANDLE;

    /** Every pipeline and how it is made, by EScenePipeline */
    FPipeline Pipelines[static_cast<int32>(EScenePipeline::Count)];
};
