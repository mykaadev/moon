#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/Library/FVulkanPipelines.h"

#include <volk.h>

/** The renderer's pipelines */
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
    /** The outlined meshes into their mask, and the outline drawn from it over the target */
    OutlineMask,
    Outline,

    /** The grid over the scene */
    Grid,

    /** The sky's tables, the light it gives the scene, in compute, and the sky behind the scene */
    SkyTransmittance,
    SkyScattering,
    SkyGroundLight,
    SkyView,
    SkyLight,
    Sky,

    /** The picture of the Milky Way, and the stars over the sky */
    MilkyWay,
    Stars,

    /** The fog in shadow, marched and then smoothed, and the haze and fog over the scene */
    FogMarch,
    FogSmooth,
    Fog,

    /** The images of the clouds' noise, their shadow, and the clouds, marched and then smoothed */
    CloudNoise,
    CloudShadow,
    CloudMarch,
    CloudSmooth,

    /** 2D sprites drawn over what is there, and 2D layers added to it */
    Sprites,
    SpriteLayers,

    /** How many pipelines there are; not a pipeline */
    Count,
};

// The renderer's pipelines, 3D and 2D, and the layout they share: the texture array, and push
// constants for every stage. Each pipeline is made from a shader built into the program, and made
// again when that shader is reloaded
//
//     Pipelines.Bind(Commands, EScenePipeline::Tonemap);
//     Pipelines.PushConstants(Commands, Constants);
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

    /** Gives the bound pipeline its Constants, one of the structs its shader reads */
    template <typename ConstantsType>
    void PushConstants(VkCommandBuffer Commands, const ConstantsType& Constants) const
    {
        static_assert(sizeof(ConstantsType) <= PushConstantBytes, "The layout takes no more bytes of push constants.");
        vkCmdPushConstants(Commands, Layout, PushStages, 0, sizeof(ConstantsType), &Constants);
    }

    /** Uses the shader Name for every pipeline made from it, from now on; waits for the GPU first. On an error the old
     *  ones stay. An error too when no pipeline uses Name */
    TResult<void> Reload(FStringView Name, TArrayView<const uint32> Spirv);

    /** The format of the image of scene light */
    static constexpr VkFormat LightFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

    /** The format of depth: 1 at the near plane, toward 0 far away. Shadow maps use it too, 1 nearest the sun */
    static constexpr VkFormat DepthFormat = VK_FORMAT_D32_SFLOAT;

    /** The format of the outline's mask: each outline's cover and whether the scene shows it */
    static constexpr VkFormat OutlineMaskFormat = VK_FORMAT_R8G8B8A8_UNORM;

    /** The format of the share of the picture that is fog in shadow, and how near the surface behind it is */
    static constexpr VkFormat FogShaftsFormat = VK_FORMAT_R16G16_SFLOAT;

    /** The formats of the images of the clouds' noise, and of the share of light that comes through them */
    static constexpr VkFormat CloudNoiseFormat = VK_FORMAT_R8G8_UNORM;
    static constexpr VkFormat CloudShadowFormat = VK_FORMAT_R8_UNORM;

    /** The bytes of push constants the layout takes */
    static constexpr uint32 PushConstantBytes = 128;

private: // Types
    // A shader file's name, without extension, and its SPIR-V built into the program
    //
    //     AddFullScreen(EScenePipeline::Sky, "Sky", FShaderCode("Sky", SkySpirv), LightFormat);
    struct FShaderCode final
    {
        /** Constructor */
        FShaderCode(const char* InName, TArrayView<const uint32> InSpirv)
            : Name(InName)
            , Spirv(InSpirv)
        {
        }

        /** The file's name */
        const char* Name = "";

        /** Its SPIR-V */
        TArrayView<const uint32> Spirv;
    };

private: // Functions
    /** Constructor */
    explicit MVulkanScenePipelines(class MVulkanDevice& InDevice);

    /** Creates the layout, describes every pipeline and makes them from the shaders built in */
    TResult<void> CreateAll();

    /** Describes every pipeline */
    void DescribeAll();

    /** Describes the pipelines that draw meshes, into the scene's light, shadow maps and the outline's mask */
    void DescribeMeshes();

    /** Describes the pipelines of the sky, the night, the fog and the clouds */
    void DescribeAir();

    /** Describes Pipeline, made from Shader and named Label; gives the description, to write what is its own */
    FPipelineDesc& Add(EScenePipeline Pipeline, const char* Label, const FShaderCode& Shader);

    /** The same for lit meshes drawn with the entry point Fragment of the mesh shader */
    FPipelineDesc& AddMesh(EScenePipeline Pipeline, const char* Label, const char* Fragment);

    /** The same for a pipeline whose shader makes its own vertices, such as a full-screen triangle, drawn into Color */
    FPipelineDesc& AddFullScreen(
        EScenePipeline Pipeline, const char* Label, const FShaderCode& Shader, VkFormat Color);

    /** The same for a compute pipeline that starts at Entry */
    FPipelineDesc& AddCompute(
        EScenePipeline Pipeline, const char* Label, const FShaderCode& Shader, const char* Entry);

private: // Variables
    /** The stages that read push constants */
    static constexpr VkShaderStageFlags PushStages =
        VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;

    /** The device */
    class MVulkanDevice& Device;

    /** The layout every pipeline shares */
    VkPipelineLayout Layout = VK_NULL_HANDLE;

    /** How every pipeline is made, and the pipeline, made again when its shader is reloaded; by EScenePipeline */
    FPipelineDesc Descs[static_cast<int32>(EScenePipeline::Count)];
    VkPipeline Handles[static_cast<int32>(EScenePipeline::Count)] = {};
};
