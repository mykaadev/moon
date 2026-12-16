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

    /** The format of the outline's mask: each outline's cover and whether the scene shows it */
    static constexpr VkFormat OutlineMaskFormat = VK_FORMAT_R8G8B8A8_UNORM;

    /** The format of the share of the picture that is fog in shadow, and how near the surface behind it is */
    static constexpr VkFormat FogShaftsFormat = VK_FORMAT_R16G16_SFLOAT;

    /** The bytes of push constants the layout takes */
    static constexpr uint32 PushConstantBytes = 128;

    /** True when every one of Types fits the push constants */
    template <typename... Types>
    static constexpr bool FitPushConstants = ((sizeof(Types) <= PushConstantBytes) && ...);

private: // Functions
    /** Constructor */
    explicit MVulkanScenePipelines(class MVulkanDevice& InDevice);

    /** Creates the layout, describes every pipeline and makes them from the shaders built in */
    TResult<void> CreateAll();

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
