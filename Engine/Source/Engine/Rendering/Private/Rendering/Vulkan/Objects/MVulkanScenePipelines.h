#pragma once

#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Types/TVulkanPipelines.h"

#include <volk.h>

/** The pipelines of 3D scenes */
enum class EScenePipeline : uint8
{
    /** Lit meshes, and lit meshes that cut out pixels by their texture */
    Mesh,
    MaskedMesh,

    /** The same meshes, which also write how far each pixel moved, for views whose edges are smoothed */
    MovingMesh,
    MovingMaskedMesh,

    /** The smoothing of edges over frames, and the views of how much of the past it kept and of what it marked as thin */
    AntiAliasTiles,
    AntiAlias,
    AntiAliasView,
    AntiAliasThin,

    /** Shadow casters by their positions alone, and casters that cut out pixels by their texture */
    Shadow,
    MaskedShadow,

    /** Shadow pages copied out of the tiles that casters are drawn into */
    ShadowCopy,

    /** Which triangle each pixel shows, and the same for meshes that cut out pixels by their texture */
    Visible,
    MaskedVisible,

    /** The light of what each pixel shows, the same with how far it moved, and a debug view mode */
    Resolve,
    MovingResolve,
    DebugResolve,

    /** The same three for a view that shows materials made of nodes */
    GraphResolve,
    MovingGraphResolve,
    DebugGraphResolve,

    /** The steps that sort the pixels of such materials by their shader */
    GraphCount,
    GraphOffset,
    GraphPlace,

    /** Water over what lies behind it, the same with how far it moved, its depth alone, and glass */
    Water,
    MovingWater,
    WaterDepth,
    Glass,

    /** Meshes in a debug view mode, their edges, their layers added up, and how often a pixel was drawn over */
    MeshDebug,
    MeshWire,
    MeshComplexity,
    MeshOverdraw,

    /** The scene's light tonemapped over the target, or into an image for the post processes */
    Tonemap,
    TonemapImage,

    /** The bloom chain's steps down and up */
    Downsample,
    Upsample,

    /** The corners of the meshes that follow a pose, in compute */
    Posing,

    /** The map of what is pushed aside, in compute */
    PushPlants,
    SwayForce,

    /** Culling: that of groups, of what is in them, and of clusters; the depth pyramid, the exposure measure and the light probe, in compute */
    GroupCull,
    ShadowGroupCull,
    Cull,
    ShadowCull,
    BlockCull,
    ClusterCull,
    SingleCull,
    Hzb,
    Exposure,
    Probe,
    ProbeSeen,

    /** The steps that keep the shadow pages, in their order, and the marking of those the camera sees */
    ShadowChange,
    ShadowSway,
    ShadowKeep,
    ShadowAsk,
    ShadowPlan,
    ShadowOffer,
    ShadowGive,
    ShadowTile,
    ShadowSettle,
    ShadowMark,

    /** The particles of effects over the scene */
    Particles,

    /** Lines, points and billboards over the scene */
    Shapes,

    /** The outlined meshes into their mask, and the outline drawn from it over the target */
    OutlineMask,
    Outline,

    /** The grid over the scene */
    Grid,

    /** The wind over the ground, for the overlays that show it: its colors, and in compute its arrows */
    WindView,
    WindArrows,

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

    /** How many pipelines there are; not a pipeline */
    Count,
};

/** The pipelines of the shader that one material graph wrote */
enum class EGraphPipeline : uint8
{
    /** The lit scene, without wind and with it */
    Lit,
    LitInWind,

    /** A view that shows something else, such as the base color */
    View,

    /** The triangles of a surface with holes, for the picture and for the shadows */
    Holes,
    HolesInWind,
    HoleShadows,
    HoleShadowsInWind,

    /** Glass, which is lit as it is drawn */
    Glass,
    GlassInWind,

    /** How many there are; not a pipeline */
    Count,
};

// The shader of one material graph, ready to run
struct FGraphPipelines final
{
    /** By EGraphPipeline; null for those that the graph has no use for */
    VkPipeline Handles[static_cast<int32>(EGraphPipeline::Count)] = {};
};

// The pipelines of 3D scenes, made the first time that a view of one draws: a game without 3D never makes them, and a GPU that cannot run them
// still draws 2D
class MVulkanScenePipelines final : public TVulkanPipelines<EScenePipeline>
{
public: // Functions
    /** Describes every pipeline for InDevice; Make makes them */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanScenePipelines>> Create(class MVulkanDevice& InDevice);

    /** One pipeline of the shader that a material graph wrote, for tools called Label. An error when it reads other structs than
     * this program fills. Any thread may call it */
    [[nodiscard]] TResult<VkPipeline> CreateGraph(EGraphPipeline Which, TArrayView<const uint32> Spirv, const char* Label) const;

    /** Whether the shader of a graph has Which, for a surface of Kind, with holes or without */
    [[nodiscard]] static bool HasGraph(EGraphPipeline Which, EMaterialKind Kind, bool bHoles);

    /** Binds Which of Graph with the texture array */
    void BindGraph(VkCommandBuffer Commands, const FGraphPipelines& Graph, EGraphPipeline Which) const;

    /** The format of depth: 1 at the near plane, toward 0 far away */
    static constexpr VkFormat DepthFormat = VK_FORMAT_D32_SFLOAT;

    /** The format of how far each pixel moved, in pixels */
    static constexpr VkFormat VelocityFormat = VK_FORMAT_R16G16_SFLOAT;

    /** The format of the visibility buffer: a visible section and a triangle */
    static constexpr VkFormat ShownFormat = VK_FORMAT_R32G32_UINT;

    /** The format of the marks of pixels that show something thin */
    static constexpr VkFormat ThinMarkFormat = VK_FORMAT_R8_UNORM;

    /** The brightness of the tiles that tell when the light changes, and its change */
    static constexpr VkFormat LightTileFormat = VK_FORMAT_R16G16_SFLOAT;

    /** The format of the outline's mask: each outline's cover and whether the scene shows it */
    static constexpr VkFormat OutlineMaskFormat = VK_FORMAT_R8G8B8A8_UNORM;

    /** The format of the share of the picture that is fog in shadow */
    static constexpr VkFormat FogShaftsFormat = VK_FORMAT_R16G16_SFLOAT;

    /** The formats of the clouds' noise images and the light share that comes through */
    static constexpr VkFormat CloudNoiseFormat = VK_FORMAT_R8G8_UNORM;
    static constexpr VkFormat CloudShadowFormat = VK_FORMAT_R8_UNORM;

private: // Functions
    /** Describes every pipeline */
    explicit MVulkanScenePipelines(class MVulkanDevice& InDevice);

    /** Describes the pipelines that draw meshes into the scene, shadow maps and mask */
    void DescribeMeshes();

    /** Describes the pipelines of the sky, the night, the fog and the clouds */
    void DescribeAir();

    /** How Which is made, but for its shader */
    [[nodiscard]] FPipelineDesc DescribeGraph(EGraphPipeline Which) const;

    /** Describes a pipeline of lit meshes drawn with the entry point Fragment of the mesh shader */
    FPipelineDesc& AddMesh(EScenePipeline Pipeline, const char* Label, const char* Fragment);

    /** Describes a pipeline that lights what the visibility buffer shows, from the entry Fragment, and for Graphs, the one
     * for views with materials made of nodes */
    void AddResolve(EScenePipeline Pipeline, EScenePipeline Graphs, const char* Label, const char* Fragment, VkFormat Second);
};
