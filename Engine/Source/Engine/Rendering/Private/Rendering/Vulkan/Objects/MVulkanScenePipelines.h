#pragma once

#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Objects/MVulkanPipelineBatch.h"

#include <volk.h>

/** The renderer's pipelines */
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

    /** The post processes' last image over the target */
    PostComposite,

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

    /** The bumps of the sprites of a 2D scene, and its lights, added up in a picture; one for flat sprites and one for bumps. Then how thick its
     * fog is at each height, in the same picture */
    SpriteBumps,
    FlatLights,
    FlatLightsOnBumps,
    FlatFog,

    /** 2D sprites drawn over what is there, those whose light is added to it, both behind fog, and 2D layers added up */
    Sprites,
    AddedSprites,
    FoggedSprites,
    FoggedAddedSprites,
    SpriteLayers,

    /** The ways that 2D sprites face, for the view that shows them */
    SpriteNormals,

    /** Water drawn among them, over a copy of what is there, and its waves as bumps */
    FlatWater,
    FlatWaterBumps,

    /** Grids of tiles drawn among them, also behind fog, their layers added up, the ways that they face, and their bumps */
    Tiles,
    FoggedTiles,
    TileLayers,
    TileNormals,
    TileBumps,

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

// The renderer's 3D and 2D pipelines and their shared layout; rebuilt when a shader reloads
class MVulkanScenePipelines final
{
public: // Functions
    /** Every pipeline, made for Device */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanScenePipelines>> Create(class MVulkanDevice& InDevice);

    /** Destroys the pipelines and their layout; the GPU must be done with them */
    ~MVulkanScenePipelines();

    MVulkanScenePipelines(const MVulkanScenePipelines&) = delete;
    MVulkanScenePipelines& operator=(const MVulkanScenePipelines&) = delete;

    /** Binds Pipeline with the texture array, for drawing or for compute; bWindBlows for a view with something that sways */
    void Bind(VkCommandBuffer Commands, EScenePipeline Pipeline, bool bWindBlows = false) const;

    /** Gives the bound pipeline its Constants, one of the structs its shader reads */
    template <typename ConstantsType>
    void PushConstants(VkCommandBuffer Commands, const ConstantsType& Constants) const
    {
        static_assert(sizeof(ConstantsType) <= PushConstantBytes, "The layout takes no more bytes of push constants.");
        vkCmdPushConstants(Commands, Layout, PushStages, 0, sizeof(ConstantsType), &Constants);
    }

    /** Starts to make every pipeline of the shader Name again, from Spirv. The old ones draw until TakeReloaded finds the new ones ready */
    void Reload(FStringView Name, TArray<uint32> Spirv);

    /** Uses what Reload started once it is ready, one shader for each call, and gives the shader's name. An error is logged and keeps the old
     * pipelines. Call it each frame */
    [[nodiscard]] TOptional<FString> TakeReloaded();

    /** One pipeline of the shader that a material graph wrote, for tools called Label. An error when it reads other structs than
     * this program fills. Any thread may call it */
    [[nodiscard]] TResult<VkPipeline> CreateGraph(EGraphPipeline Which, TArrayView<const uint32> Spirv, const char* Label) const;

    /** Whether the shader of a graph has Which, for a surface of Kind, with holes or without */
    [[nodiscard]] static bool HasGraph(EGraphPipeline Which, EMaterialKind Kind, bool bHoles);

    /** Binds Which of Graph with the texture array */
    void BindGraph(VkCommandBuffer Commands, const FGraphPipelines& Graph, EGraphPipeline Which) const;

    /** Makes the pipeline of a pass after the tonemap, numbered by how many came before it */
    TResult<void> AddPostProcess(const struct FPostProcessDesc& Desc);

    /** Binds the post process Index with the texture array */
    void BindPostProcess(VkCommandBuffer Commands, int32 Index) const;

    /** How many post processes there are */
    [[nodiscard]] int32 GetPostProcessCount() const { return PostProcesses.Num(); }

    /** Whether the post process Index reads the scene's depth */
    [[nodiscard]] bool ReadsDepth(int32 Index) const { return PostProcesses[Index]->bReadsDepth; }

    /** The format of the image of scene light */
    static constexpr VkFormat LightFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

    /** The format of depth: 1 at the near plane, toward 0 far away */
    static constexpr VkFormat DepthFormat = VK_FORMAT_D32_SFLOAT;

    /** The format of how far each pixel moved, in pixels */
    static constexpr VkFormat VelocityFormat = VK_FORMAT_R16G16_SFLOAT;

    /** Of the bumps of sprites: how far each tilts to the right and down on the picture */
    static constexpr VkFormat BumpFormat = VK_FORMAT_R16G16_SFLOAT;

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

    /** The bytes of push constants the layout takes */
    static constexpr uint32 PushConstantBytes = 128;

private: // Types
    // A shader file's name without extension, and its SPIR-V built into the program
    struct FShaderCode final
    {
        /** Constructor */
        FShaderCode(const char* InName, TArrayView<const uint32> InSpirv, bool bInAsksWind = false)
            : Name(InName)
            , Spirv(InSpirv)
            , bAsksWind(bInAsksWind)
        {
        }

        /** The file's name */
        const char* Name = "";

        /** Its SPIR-V */
        TArrayView<const uint32> Spirv;

        /** Whether it asks for the wind */
        bool bAsksWind = false;
    };

    // A pass a module added after the tonemap, with the names its description points at
    struct FPostPipeline final
    {
        /** The shader file's name, the pipeline's name and its fragment entry point */
        FString Shader;
        FString Label;
        FString Fragment;

        /** Whether it reads the scene's depth */
        bool bReadsDepth = false;

        /** How it is made, and the pipeline */
        FPipelineDesc Desc;
        VkPipeline Handle = VK_NULL_HANDLE;
    };

    // A shader that changed while the program runs
    struct FReload final
    {
        /** The shader file's name, and its new SPIR-V */
        FString Name;
        TArray<uint32> Spirv;

        /** Where its pipelines go */
        TArray<VkPipeline*> Targets;

        /** The pipelines, which end before the SPIR-V they are made from; none before its turn */
        TUniquePtr<MVulkanPipelineBatch> Batch;
    };

private: // Functions
    /** Constructor */
    explicit MVulkanScenePipelines(class MVulkanDevice& InDevice);

    /** Creates the layout, describes every pipeline and makes them from the shaders built in */
    TResult<void> CreateAll();

    /** Adds how the pipeline Index is made to OutDescs, and where it goes to OutHandles: twice for one that asks for the wind */
    void AddMakings(int32 Index, TArray<FPipelineDesc>& OutDescs, TArray<VkPipeline*>& OutHandles);

    /** Starts to make the pipelines of Reload; an error when it reads other structs than this program fills */
    [[nodiscard]] TResult<void> StartReload(FReload& Reload);

    /** Describes every pipeline */
    void DescribeAll();

    /** Describes the pipelines that draw meshes into the scene, shadow maps and mask */
    void DescribeMeshes();

    /** Describes the pipelines of the sky, the night, the fog and the clouds */
    void DescribeAir();

    /** How Which is made, but for its shader */
    [[nodiscard]] FPipelineDesc DescribeGraph(EGraphPipeline Which) const;

    /** Describes Pipeline, made from Shader and named Label */
    FPipelineDesc& Add(EScenePipeline Pipeline, const char* Label, const FShaderCode& Shader);

    /** The same for lit meshes drawn with the entry point Fragment of the mesh shader */
    FPipelineDesc& AddMesh(EScenePipeline Pipeline, const char* Label, const char* Fragment);

    /** The same for a pipeline that lights what the visibility buffer shows, from the entry Fragment, and for Graphs, the one
     * for views with materials made of nodes */
    void AddResolve(EScenePipeline Pipeline, EScenePipeline Graphs, const char* Label, const char* Fragment, VkFormat Second);

    /** The same for a pipeline whose shader makes its own vertices, drawn into Color */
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

    /** How every pipeline is made, and the pipeline itself, by EScenePipeline */
    FPipelineDesc Descs[static_cast<int32>(EScenePipeline::Count)];
    VkPipeline Handles[static_cast<int32>(EScenePipeline::Count)] = {};

    /** The same for views with something that sways; null for those that do not ask for the wind */
    VkPipeline WindHandles[static_cast<int32>(EScenePipeline::Count)] = {};

    /** The passes modules added after the tonemap, by the index their runs name */
    TArray<TUniquePtr<FPostPipeline>> PostProcesses;

    /** The shaders that changed, the oldest first. Only the first is being made */
    TArray<TUniquePtr<FReload>> Reloads;
};
