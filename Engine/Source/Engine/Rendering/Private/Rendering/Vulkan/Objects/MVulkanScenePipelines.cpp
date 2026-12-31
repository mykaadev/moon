#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"

#include "Assets/Meshes/Types/FMeshData.h"
#include "Rendering/Libraries/LShaderLayoutLibrary.h"
#include "Rendering/Libraries/LStarCatalogLibrary.h"
#include "Rendering/Objects/MInstanceScene.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Types/FPostProcessScene.h"
#include "Rendering/Types/FShaderStructs.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include "Shaders/AntiAlias.layout.h"
#include "Shaders/AntiAlias.spv.h"
#include "Shaders/BlockCull.layout.h"
#include "Shaders/BlockCull.spv.h"
#include "Shaders/Bloom.layout.h"
#include "Shaders/Bloom.spv.h"
#include "Shaders/CloudMarch.layout.h"
#include "Shaders/CloudMarch.spv.h"
#include "Shaders/CloudNoise.layout.h"
#include "Shaders/CloudNoise.spv.h"
#include "Shaders/ClusterCull.layout.h"
#include "Shaders/ClusterCull.spv.h"
#include "Shaders/Cull.layout.h"
#include "Shaders/Cull.spv.h"
#include "Shaders/Exposure.layout.h"
#include "Shaders/Exposure.spv.h"
#include "Shaders/Fog.layout.h"
#include "Shaders/Fog.spv.h"
#include "Shaders/GraphSort.layout.h"
#include "Shaders/GraphSort.spv.h"
#include "Shaders/GraphVersion.spv.h"
#include "Shaders/Grid.layout.h"
#include "Shaders/Grid.spv.h"
#include "Shaders/GroupCull.layout.h"
#include "Shaders/GroupCull.spv.h"
#include "Shaders/Hzb.layout.h"
#include "Shaders/Hzb.spv.h"
#include "Shaders/Mesh.layout.h"
#include "Shaders/Mesh.spv.h"
#include "Shaders/MilkyWay.spv.h"
#include "Shaders/Outline.layout.h"
#include "Shaders/Outline.spv.h"
#include "Shaders/OutlineMask.layout.h"
#include "Shaders/OutlineMask.spv.h"
#include "Shaders/Particles.layout.h"
#include "Shaders/Particles.spv.h"
#include "Shaders/Posing.layout.h"
#include "Shaders/Posing.spv.h"
#include "Shaders/PushPlants.layout.h"
#include "Shaders/PushPlants.spv.h"
#include "Shaders/Probe.layout.h"
#include "Shaders/Probe.spv.h"
#include "Shaders/Shadow.layout.h"
#include "Shaders/Shadow.spv.h"
#include "Shaders/ShadowMark.layout.h"
#include "Shaders/ShadowMark.spv.h"
#include "Shaders/ShadowUpdate.layout.h"
#include "Shaders/ShadowUpdate.spv.h"
#include "Shaders/Shapes.layout.h"
#include "Shaders/Shapes.spv.h"
#include "Shaders/Sky.layout.h"
#include "Shaders/Sky.spv.h"
#include "Shaders/SkyLight.layout.h"
#include "Shaders/SkyLight.spv.h"
#include "Shaders/SkyTables.layout.h"
#include "Shaders/SkyTables.spv.h"
#include "Shaders/Stars.layout.h"
#include "Shaders/Stars.spv.h"
#include "Shaders/SwayForce.layout.h"
#include "Shaders/SwayForce.spv.h"
#include "Shaders/Tonemap.layout.h"
#include "Shaders/Tonemap.spv.h"
#include "Shaders/Visibility.layout.h"
#include "Shaders/Visibility.spv.h"
#include "Shaders/WindView.layout.h"
#include "Shaders/WindView.spv.h"

#include <cstddef>

// They ask for no more than the base and the scene features of MVulkanDevice give
static constexpr EShaderCapability SceneCapabilities[] = {EShaderCapability::Shader, EShaderCapability::ImageQuery, EShaderCapability::DrawParameters,
    EShaderCapability::NonUniform, EShaderCapability::RuntimeDescriptorArray, EShaderCapability::NonUniformImages, EShaderCapability::BufferAddresses,
    EShaderCapability::Geometry, EShaderCapability::Int64, EShaderCapability::ClipDistance, EShaderCapability::Subgroups,
    EShaderCapability::SubgroupVote, EShaderCapability::SubgroupArithmetic, EShaderCapability::SubgroupBallot};
static_assert(LShaderLayoutLibrary::AsksOnly(SceneCapabilities,
    AntiAliasSpirv, BlockCullSpirv, BloomSpirv, CloudMarchSpirv, CloudNoiseSpirv, ClusterCullSpirv, CullSpirv, ExposureSpirv, FogSpirv,
    GraphSortSpirv, GraphVersionSpirv, GridSpirv, GroupCullSpirv, HzbSpirv, MeshSpirv, MilkyWaySpirv, OutlineSpirv, OutlineMaskSpirv,
    ParticlesSpirv, PosingSpirv, PushPlantsSpirv, ProbeSpirv, ShadowSpirv, ShadowMarkSpirv, ShadowUpdateSpirv, ShapesSpirv, SkySpirv,
    SkyLightSpirv, SkyTablesSpirv, StarsSpirv, SwayForceSpirv, TonemapSpirv, VisibilitySpirv, WindViewSpirv));

// Each struct the scene's shaders read places its fields where they do
static_assert(LShaderLayoutLibrary::Matches<FSceneConstants>(MeshLayout, "FSceneConstants"));
static_assert(LShaderLayoutLibrary::Matches<FShadowPageConstants>(MeshLayout, "FShadowPages"));
static_assert(LShaderLayoutLibrary::Matches<FShadowLevelConstants>(MeshLayout, "FShadowLevel"));
static_assert(LShaderLayoutLibrary::Matches<FCloudConstants>(MeshLayout, "FClouds"));
static_assert(LShaderLayoutLibrary::Matches<MInstanceScene::FPrimitive>(MeshLayout, "FPrimitive"));
static_assert(LShaderLayoutLibrary::Matches<MInstanceScene::FSection>(MeshLayout, "FSection"));
static_assert(LShaderLayoutLibrary::Matches<FLightGridConstants>(MeshLayout, "FLightGrid"));
static_assert(LShaderLayoutLibrary::Matches<FDrawLight>(MeshLayout, "FLight"));
static_assert(LShaderLayoutLibrary::Matches<FExposureState>(MeshLayout, "FExposure"));
static_assert(LShaderLayoutLibrary::Matches<FMeshConstants>(MeshLayout, "FMeshConstants"));
static_assert(LShaderLayoutLibrary::Matches<FGpuMaterial>(MeshLayout, "FMaterial"));
static_assert(LShaderLayoutLibrary::Matches<FBatchDraw>(MeshLayout, "FBatchDraw"));
static_assert(LShaderLayoutLibrary::Matches<FMeshConstants>(VisibilityLayout, "FMeshConstants"));
static_assert(LShaderLayoutLibrary::Matches<FMeshSource>(VisibilityLayout, "FMeshSource"));
static_assert(LShaderLayoutLibrary::Matches<FMeshConstants>(GraphSortLayout, "FMeshConstants"));
static_assert(LShaderLayoutLibrary::Matches<FGraphPixels>(GraphSortLayout, "FGraphPixels"));
static_assert(LShaderLayoutLibrary::Matches<FPosingConstants>(PosingLayout, "FPosingConstants"));
static_assert(LShaderLayoutLibrary::Matches<FPushConstants>(PushPlantsLayout, "FPushConstants"));
static_assert(LShaderLayoutLibrary::Matches<FRenderPusher>(PushPlantsLayout, "FPusher"));
static_assert(LShaderLayoutLibrary::Matches<FSwayForceConstants>(SwayForceLayout, "FSwayForceConstants"));
static_assert(LShaderLayoutLibrary::Matches<FGpuSwayKind>(SwayForceLayout, "FSwayKind"));
static_assert(LShaderLayoutLibrary::Matches<FGpuSwayForce>(SwayForceLayout, "FSwayForce"));
static_assert(LShaderLayoutLibrary::Matches<FGpuMovement>(SwayForceLayout, "FMovement"));
static_assert(LShaderLayoutLibrary::Matches<MSceneGroups::FGroup>(GroupCullLayout, "FSceneGroup"));
static_assert(LShaderLayoutLibrary::Matches<FGroupTask>(GroupCullLayout, "FGroupTask"));
static_assert(LShaderLayoutLibrary::Matches<FGroupList>(GroupCullLayout, "FGroupList"));
static_assert(LShaderLayoutLibrary::Matches<FGroupWork>(GroupCullLayout, "FGroupWork"));
static_assert(LShaderLayoutLibrary::Matches<FGroupCullConstants>(GroupCullLayout, "FGroupCullConstants"));
static_assert(LShaderLayoutLibrary::Matches<MInstanceScene::FPrimitive>(CullLayout, "FPrimitive"));
static_assert(LShaderLayoutLibrary::Matches<MInstanceScene::FSection>(CullLayout, "FSection"));
static_assert(LShaderLayoutLibrary::Matches<FCullView>(CullLayout, "FCullView"));
static_assert(LShaderLayoutLibrary::Matches<FGpuDetailRule>(CullLayout, "FDetailRule"));
static_assert(LShaderLayoutLibrary::Matches<FDrawCommand>(CullLayout, "FDrawCommand"));
static_assert(LShaderLayoutLibrary::Matches<FCullCounts>(CullLayout, "FCullCounts"));
static_assert(LShaderLayoutLibrary::Matches<FBatchDraw>(CullLayout, "FBatchDraw"));
static_assert(LShaderLayoutLibrary::Matches<FCullConstants>(CullLayout, "FCullConstants"));
static_assert(LShaderLayoutLibrary::Matches<FOcclusion>(CullLayout, "FOcclusion"));
static_assert(LShaderLayoutLibrary::Matches<FClusterWork>(CullLayout, "FClusterWork"));
static_assert(LShaderLayoutLibrary::Matches<FClusterTask>(CullLayout, "FClusterTask"));
static_assert(LShaderLayoutLibrary::Matches<FSingleCluster>(CullLayout, "FSingleCluster"));
static_assert(LShaderLayoutLibrary::Matches<FClusterBin>(CullLayout, "FClusterBin"));
static_assert(LShaderLayoutLibrary::Matches<FClusterDispatch>(CullLayout, "FClusterDispatch"));
static_assert(LShaderLayoutLibrary::Matches<FClusterCullConstants>(ClusterCullLayout, "FClusterCullConstants"));
static_assert(LShaderLayoutLibrary::Matches<FClusterCullConstants>(BlockCullLayout, "FClusterCullConstants"));
static_assert(LShaderLayoutLibrary::Matches<FGpuClusterBlock>(BlockCullLayout, "FClusterBlock"));
static_assert(LShaderLayoutLibrary::Matches<FGpuCluster>(ClusterCullLayout, "FCluster"));
static_assert(LShaderLayoutLibrary::Matches<FGpuClusterGroup>(ClusterCullLayout, "FClusterGroup"));
static_assert(LShaderLayoutLibrary::Matches<FClusterDraw>(ClusterCullLayout, "FClusterDraw"));
static_assert(LShaderLayoutLibrary::Matches<FClusterPlace>(ClusterCullLayout, "FClusterPlace"));
static_assert(LShaderLayoutLibrary::Matches<FHzbConstants>(HzbLayout, "FHzbConstants"));
static_assert(LShaderLayoutLibrary::Matches<MInstanceScene::FPrimitive>(ShadowLayout, "FPrimitive"));
static_assert(LShaderLayoutLibrary::Matches<MInstanceScene::FSection>(ShadowLayout, "FSection"));
static_assert(LShaderLayoutLibrary::Matches<FShadowConstants>(ShadowLayout, "FShadowConstants"));
static_assert(LShaderLayoutLibrary::Matches<FShadowPageConstants>(ShadowLayout, "FShadowPages"));
static_assert(LShaderLayoutLibrary::Matches<FShadowInstance>(ShadowLayout, "FShadowInstance"));
static_assert(LShaderLayoutLibrary::Matches<FShadowUpdateConstants>(ShadowUpdateLayout, "FShadowUpdateConstants"));
static_assert(LShaderLayoutLibrary::Matches<MInstanceScene::FChangedCaster>(ShadowUpdateLayout, "FChangedCaster"));
static_assert(LShaderLayoutLibrary::Matches<FShadowArgs>(ShadowUpdateLayout, "FShadowArgs"));
static_assert(LShaderLayoutLibrary::Matches<FShadowPageRecord>(ShadowUpdateLayout, "FShadowPage"));
static_assert(LShaderLayoutLibrary::Matches<FShadowPageCounts>(ShadowUpdateLayout, "FShadowPageCounts"));
static_assert(LShaderLayoutLibrary::Matches<FShadowPageState>(ShadowUpdateLayout, "FShadowPageState"));
static_assert(LShaderLayoutLibrary::Matches<FShadowInstanceCount>(ShadowUpdateLayout, "FShadowInstanceCount"));
static_assert(LShaderLayoutLibrary::Matches<FShadowMarkConstants>(ShadowMarkLayout, "FShadowMarkConstants"));
static_assert(LShaderLayoutLibrary::Matches<FGpuMaterial>(ShadowLayout, "FMaterial"));
static_assert(LShaderLayoutLibrary::Matches<FWindSource>(ShadowLayout, "FWindSource"));
static_assert(LShaderLayoutLibrary::Matches<FWindState>(ShadowLayout, "FWindState"));
static_assert(LShaderLayoutLibrary::Matches<FWindGridHead>(ShadowLayout, "FWindGridHead"));
static_assert(LShaderLayoutLibrary::Matches<FWindConstants>(ShadowLayout, "FWind"));
static_assert(LShaderLayoutLibrary::Matches<FAntiAliasConstants>(AntiAliasLayout, "FAntiAliasConstants"));
static_assert(LShaderLayoutLibrary::Matches<FSceneConstants>(AntiAliasLayout, "FSceneConstants"));
static_assert(LShaderLayoutLibrary::Matches<FTonemapConstants>(TonemapLayout, "FTonemapConstants"));
static_assert(LShaderLayoutLibrary::Matches<FBloomConstants>(BloomLayout, "FBloomConstants"));
static_assert(LShaderLayoutLibrary::Matches<FExposureConstants>(ExposureLayout, "FExposureConstants"));
static_assert(LShaderLayoutLibrary::Matches<FProbeConstants>(ProbeLayout, "FProbeConstants"));
static_assert(LShaderLayoutLibrary::Matches<FProbeResult>(ProbeLayout, "FProbeResult"));
static_assert(LShaderLayoutLibrary::Matches<FShapeConstants>(ShapesLayout, "FShapeConstants"));
static_assert(LShaderLayoutLibrary::Matches<FDrawShape>(ShapesLayout, "FShape"));
static_assert(LShaderLayoutLibrary::Matches<FParticleConstants>(ParticlesLayout, "FParticleConstants"));
static_assert(LShaderLayoutLibrary::Matches<FDrawParticleGroup>(ParticlesLayout, "FParticleGroup"));
static_assert(LShaderLayoutLibrary::Matches<FSceneConstants>(ParticlesLayout, "FSceneConstants"));
static_assert(LShaderLayoutLibrary::Matches<MInstanceScene::FPrimitive>(OutlineMaskLayout, "FPrimitive"));
static_assert(LShaderLayoutLibrary::Matches<MInstanceScene::FSection>(OutlineMaskLayout, "FSection"));
static_assert(LShaderLayoutLibrary::Matches<FOutlineMaskConstants>(OutlineMaskLayout, "FOutlineMaskConstants"));
static_assert(LShaderLayoutLibrary::Matches<FOutlineConstants>(OutlineLayout, "FOutlineConstants"));
static_assert(LShaderLayoutLibrary::Matches<FGridConstants>(GridLayout, "FGridConstants"));
static_assert(LShaderLayoutLibrary::Matches<FWindViewConstants>(WindViewLayout, "FWindViewConstants"));
static_assert(LShaderLayoutLibrary::Matches<FShaderShapes>(WindViewLayout, "FDebugShapes"));
static_assert(LShaderLayoutLibrary::Matches<FWindConstants>(WindViewLayout, "FWind"));
static_assert(LShaderLayoutLibrary::Matches<FPostProcessScene>(WindViewLayout, "FPostProcessScene"));
static_assert(LShaderLayoutLibrary::Matches<FSkyTableConstants>(SkyTablesLayout, "FSkyTableConstants"));
static_assert(LShaderLayoutLibrary::Matches<FSkyLightConstants>(SkyLightLayout, "FSkyLightConstants"));
static_assert(LShaderLayoutLibrary::Matches<FSceneConstants>(SkyLightLayout, "FSceneConstants"));
static_assert(LShaderLayoutLibrary::Matches<FSkyConstants>(SkyLayout, "FSkyConstants"));
static_assert(LShaderLayoutLibrary::Matches<FSceneConstants>(SkyLayout, "FSceneConstants"));
static_assert(LShaderLayoutLibrary::Matches<FStarConstants>(StarsLayout, "FStarConstants"));
static_assert(LShaderLayoutLibrary::Matches<LStarCatalogLibrary::FStar>(StarsLayout, "FStar"));
static_assert(LShaderLayoutLibrary::Matches<FSceneConstants>(StarsLayout, "FSceneConstants"));
static_assert(LShaderLayoutLibrary::Matches<FFogConstants>(FogLayout, "FFogConstants"));
static_assert(LShaderLayoutLibrary::Matches<FSceneConstants>(FogLayout, "FSceneConstants"));
static_assert(LShaderLayoutLibrary::Matches<FCloudNoiseConstants>(CloudNoiseLayout, "FCloudNoiseConstants"));
static_assert(LShaderLayoutLibrary::Matches<FCloudMarchConstants>(CloudMarchLayout, "FCloudMarchConstants"));
static_assert(LShaderLayoutLibrary::Matches<FSceneConstants>(CloudMarchLayout, "FSceneConstants"));

TResult<TUniquePtr<MVulkanScenePipelines>> MVulkanScenePipelines::Create(MVulkanDevice& InDevice)
{
    TUniquePtr<MVulkanScenePipelines> Pipelines(new MVulkanScenePipelines(InDevice));
    ENGINE_RETURN_IF_ERROR(Pipelines->CreateLayout());
    return Pipelines;
}

MVulkanScenePipelines::MVulkanScenePipelines(MVulkanDevice& InDevice)
    : TVulkanPipelines(InDevice)
{
    static constexpr VkFormat Target = MVulkanFrames::ColorFormat;
    DescribeMeshes();
    DescribeAir();

    // The picture the post processes start from: replaced whole, in the target's format
    AddFullScreen(EScenePipeline::TonemapImage, "Tonemap into an image", FShaderCode("Tonemap", TonemapSpirv), Target);
    AddCompute(EScenePipeline::Posing, "Posing", FShaderCode("Posing", PosingSpirv), "PoseMain");
    AddCompute(EScenePipeline::PushPlants, "What is pushed aside", FShaderCode("PushPlants", PushPlantsSpirv), "PushMain");
    AddCompute(EScenePipeline::SwayForce, "What moves plants", FShaderCode("SwayForce", SwayForceSpirv), "ForceMain");
    AddCompute(EScenePipeline::GroupCull, "Culling of groups", FShaderCode("GroupCull", GroupCullSpirv), "GroupCullMain");
    AddCompute(EScenePipeline::ShadowGroupCull, "Culling of groups for shadows", FShaderCode("GroupCull", GroupCullSpirv),
        "ShadowGroupCullMain");
    AddCompute(EScenePipeline::Cull, "Culling", FShaderCode("Cull", CullSpirv), "CullMain");
    AddCompute(EScenePipeline::ShadowCull, "Culling for shadows", FShaderCode("Cull", CullSpirv), "ShadowCullMain");
    AddCompute(EScenePipeline::BlockCull, "Culling of cluster blocks", FShaderCode("BlockCull", BlockCullSpirv),
        "BlockCullMain");
    AddCompute(EScenePipeline::ClusterCull, "Culling of clusters", FShaderCode("ClusterCull", ClusterCullSpirv),
        "ClusterCullMain");
    AddCompute(EScenePipeline::SingleCull, "Culling of single clusters", FShaderCode("ClusterCull", ClusterCullSpirv),
        "SingleCullMain");
    AddCompute(EScenePipeline::Hzb, "Depth pyramid", FShaderCode("Hzb", HzbSpirv), "HzbMain");
    AddCompute(EScenePipeline::Exposure, "Exposure", FShaderCode("Exposure", ExposureSpirv), "MeasureMain");
    AddCompute(EScenePipeline::Probe, "Probe", FShaderCode("Probe", ProbeSpirv), "ProbeMain");
    AddCompute(EScenePipeline::ProbeSeen, "Probe of one frame", FShaderCode("Probe", ProbeSpirv), "SeenMain");

    const FShaderCode Update = FShaderCode("ShadowUpdate", ShadowUpdateSpirv);
    AddCompute(EScenePipeline::ShadowChange, "Shadow pages changed", Update, "ChangeMain");
    AddCompute(EScenePipeline::ShadowSway, "Shadow pages that sway", Update, "SwayMain");
    AddCompute(EScenePipeline::ShadowKeep, "Shadow pages kept", Update, "KeepMain");
    AddCompute(EScenePipeline::ShadowAsk, "Shadow pages asked for", Update, "AskMain");
    AddCompute(EScenePipeline::ShadowPlan, "Shadow pages planned", Update, "PlanMain");
    AddCompute(EScenePipeline::ShadowOffer, "Shadow pages offered", Update, "OfferMain");
    AddCompute(EScenePipeline::ShadowGive, "Shadow pages given", Update, "GiveMain");
    AddCompute(EScenePipeline::ShadowTile, "Shadow tiles given", Update, "TileMain");
    AddCompute(EScenePipeline::ShadowSettle, "Shadow pages without a tile", Update, "SettleMain");
    AddCompute(EScenePipeline::ShadowMark, "Shadow pages marked", FShaderCode("ShadowMark", ShadowMarkSpirv), "MarkMain");

    const FShaderCode AntiAlias = FShaderCode("AntiAlias", AntiAliasSpirv);
    AddFullScreen(EScenePipeline::AntiAliasTiles, "Anti-aliasing light tiles", AntiAlias, LightTileFormat).Fragment = "TilesMain";
    AddFullScreen(EScenePipeline::AntiAlias, "Anti-aliasing", AntiAlias, LightFormat).Second = ThinMarkFormat;
    AddFullScreen(EScenePipeline::AntiAliasView, "Anti-aliasing history", AntiAlias, LightFormat).Fragment = "ViewMain";
    AddFullScreen(EScenePipeline::AntiAliasThin, "Anti-aliasing thin pixels", AntiAlias, LightFormat).Fragment = "ThinMain";

    const FShaderCode Bloom = FShaderCode("Bloom", BloomSpirv);
    AddFullScreen(EScenePipeline::Downsample, "Bloom down", Bloom, LightFormat).Fragment = "DownsampleMain";
    FPipelineDesc& Upsample = AddFullScreen(EScenePipeline::Upsample, "Bloom up", Bloom, LightFormat);
    Upsample.Fragment = "UpsampleMain";
    Upsample.Blend = EBlend::Add;

    // Drawn over the target
    const FShaderCode Tonemap = FShaderCode("Tonemap", TonemapSpirv);
    AddFullScreen(EScenePipeline::Tonemap, "Tonemap", Tonemap, Target).Blend = EBlend::Over;
    AddFullScreen(EScenePipeline::Shapes, "Shapes", FShaderCode("Shapes", ShapesSpirv), Target).Blend = EBlend::Over;
    AddFullScreen(EScenePipeline::Outline, "Outline", FShaderCode("Outline", OutlineSpirv), Target).Blend =
        EBlend::Over;
    AddFullScreen(EScenePipeline::Grid, "Grid", FShaderCode("Grid", GridSpirv), Target).Blend = EBlend::Over;
    const FShaderCode WindView = FShaderCode("WindView", WindViewSpirv);
    AddFullScreen(EScenePipeline::WindView, "Wind over the ground", WindView, Target).Blend = EBlend::Over;
    AddCompute(EScenePipeline::WindArrows, "Wind arrows", WindView, "ArrowMain");
}

TResult<VkPipeline> MVulkanScenePipelines::CreateGraph(EGraphPipeline Which, TArrayView<const uint32> Spirv, const char* Label) const
{
    if (!GetDevice().DrawsScenes())
    {
        return MakeError("This graphics card cannot draw 3D.");
    }

    // It is compiled from the shader files as they are now, or was at some time
    static const FShaderStructs Built = FShaderStructs(GraphVersionSpirv);
    ENGINE_RETURN_IF_ERROR(FShaderStructs(Spirv).Match(Built));
    FPipelineDesc Desc = DescribeGraph(Which);
    Desc.Label = Label;
    return LVulkanPipelinesLibrary::Create(GetDevice(), Desc, Spirv, GetLayout());
}

FPipelineDesc MVulkanScenePipelines::DescribeGraph(EGraphPipeline Which) const
{
    // What draws triangles is made like the engine's own, whose shader places the corners
    const auto MakeDrawn = [this](EScenePipeline Like, const char* Vertex, const char* Fragment, bool bWind)
    {
        FPipelineDesc Desc = GetDesc(Like);
        Desc.VertexSpirv = Desc.Spirv;
        Desc.Vertex = Vertex;
        Desc.Fragment = Fragment;
        Desc.bWindBlows = bWind;
        return Desc;
    };
    switch (Which)
    {
    case EGraphPipeline::Holes:
    case EGraphPipeline::HolesInWind:
        return MakeDrawn(EScenePipeline::MaskedVisible, "HoleVertexMain", "HolesMain", Which == EGraphPipeline::HolesInWind);
    case EGraphPipeline::HoleShadows:
    case EGraphPipeline::HoleShadowsInWind:
        return MakeDrawn(EScenePipeline::MaskedShadow, "HoleVertexMain", "HoleShadowMain", Which == EGraphPipeline::HoleShadowsInWind);
    case EGraphPipeline::Glass:
    case EGraphPipeline::GlassInWind:
        return MakeDrawn(EScenePipeline::Glass, "VertexMain", "GlassMain", Which == EGraphPipeline::GlassInWind);
    default:
        break;
    }
    FPipelineDesc Desc;
    Desc.Compute = "ShadeMain";
    Desc.bWindBlows = Which != EGraphPipeline::Lit;
    Desc.bShowsView = Which == EGraphPipeline::View;
    return Desc;
}

bool MVulkanScenePipelines::HasGraph(EGraphPipeline Which, EMaterialKind Kind, bool bHoles)
{
    switch (Which)
    {
    case EGraphPipeline::Lit:
    case EGraphPipeline::LitInWind:
    case EGraphPipeline::View:
        return Kind == EMaterialKind::Solid;
    case EGraphPipeline::Holes:
    case EGraphPipeline::HolesInWind:
    case EGraphPipeline::HoleShadows:
    case EGraphPipeline::HoleShadowsInWind:
        return Kind == EMaterialKind::Solid && bHoles;
    case EGraphPipeline::Glass:
    case EGraphPipeline::GlassInWind:
        return Kind == EMaterialKind::Glass;
    default:
        return false;
    }
}

void MVulkanScenePipelines::BindGraph(VkCommandBuffer Commands, const FGraphPipelines& Graph, EGraphPipeline Which) const
{
    const VkPipelineBindPoint BindPoint = Which <= EGraphPipeline::View ? VK_PIPELINE_BIND_POINT_COMPUTE : VK_PIPELINE_BIND_POINT_GRAPHICS;
    const VkDescriptorSet TextureSet = GetDevice().GetTextureSet();
    vkCmdBindPipeline(Commands, BindPoint, Graph.Handles[static_cast<int32>(Which)]);
    vkCmdBindDescriptorSets(Commands, BindPoint, GetLayout(), 0, 1, &TextureSet, 0, nullptr);
}

void MVulkanScenePipelines::DescribeMeshes()
{
    AddMesh(EScenePipeline::Mesh, "Meshes", "FragmentMain");
    AddMesh(EScenePipeline::MaskedMesh, "Masked meshes", "MaskedMain");
    AddMesh(EScenePipeline::MovingMesh, "Moving meshes", "MovingMain").Second = VelocityFormat;
    AddMesh(EScenePipeline::MovingMaskedMesh, "Moving masked meshes", "MovingMaskedMain").Second = VelocityFormat;
    AddMesh(EScenePipeline::Water, "Water", "WaterMain");
    AddMesh(EScenePipeline::MovingWater, "Moving water", "MovingWaterMain").Second = VelocityFormat;
    FPipelineDesc& Glass = AddMesh(EScenePipeline::Glass, "Glass", "GlassMain");
    Glass.Blend = EBlend::Through;
    Glass.bWritesDepth = false;
    AddMesh(EScenePipeline::MeshDebug, "Meshes in a view mode", "FragmentDebug").Vertex = "DebugVertexMain";
    FPipelineDesc& Wire = AddMesh(EScenePipeline::MeshWire, "Meshes' edges", "FragmentDebug");
    Wire.Vertex = "DebugVertexMain";
    Wire.bWire = true;
    FPipelineDesc& Complexity = AddMesh(EScenePipeline::MeshComplexity, "Meshes' layers", "FragmentDebug");
    Complexity.Vertex = "DebugVertexMain";
    Complexity.Blend = EBlend::Add;
    Complexity.bDepthTest = false;
    FPipelineDesc& Overdraw = AddMesh(EScenePipeline::MeshOverdraw, "Meshes' overdraw", "FragmentDebug");
    Overdraw.Vertex = "DebugVertexMain";
    Overdraw.Blend = EBlend::Add;

    const FShaderCode ShownCode = FShaderCode("Visibility", VisibilitySpirv, true);
    FPipelineDesc& Visible = Add(EScenePipeline::Visible, "Visibility", ShownCode);
    Visible.Fragment = "FragmentMain";
    Visible.Input = EVertexInput::Position;
    Visible.bSetsFaces = true;
    FPipelineDesc& MaskedVisible = Add(EScenePipeline::MaskedVisible, "Cut-out visibility", ShownCode);
    MaskedVisible.Vertex = "MaskedVertexMain";
    MaskedVisible.Fragment = "MaskedMain";
    MaskedVisible.Input = EVertexInput::Mesh;
    Visible.Color = MaskedVisible.Color = ShownFormat;
    FPipelineDesc& WaterDepth = Add(EScenePipeline::WaterDepth, "Water's depth", ShownCode);
    WaterDepth.Input = EVertexInput::Position;
    WaterDepth.bSetsFaces = true;
    Visible.Depth = MaskedVisible.Depth = WaterDepth.Depth = DepthFormat;
    AddResolve(EScenePipeline::Resolve, EScenePipeline::GraphResolve, "Light of what is visible", "ResolveMain", VK_FORMAT_UNDEFINED);
    AddResolve(EScenePipeline::MovingResolve, EScenePipeline::MovingGraphResolve, "Light and movement of what is visible", "MovingResolveMain", VelocityFormat);
    AddResolve(EScenePipeline::DebugResolve, EScenePipeline::DebugGraphResolve, "What is visible in a view mode", "DebugResolveMain", VK_FORMAT_UNDEFINED);
    const FShaderCode Sort = FShaderCode("GraphSort", GraphSortSpirv);
    AddCompute(EScenePipeline::GraphCount, "Pixels of each material graph", Sort, "CountMain");
    AddCompute(EScenePipeline::GraphOffset, "Room for each material graph", Sort, "OffsetMain");
    AddCompute(EScenePipeline::GraphPlace, "Sorting by material graph", Sort, "PlaceMain");

    const FShaderCode ShadowCode = FShaderCode("Shadow", ShadowSpirv, true);
    FPipelineDesc& Shadow = Add(EScenePipeline::Shadow, "Shadows", ShadowCode);
    Shadow.Input = EVertexInput::Position;
    Shadow.Depth = DepthFormat;
    FPipelineDesc& MaskedShadow = Add(EScenePipeline::MaskedShadow, "Cut-out shadows", ShadowCode);
    MaskedShadow.Vertex = "MaskedVertexMain";
    MaskedShadow.Fragment = "MaskedFragmentMain";
    MaskedShadow.Input = EVertexInput::Mesh;
    MaskedShadow.Depth = DepthFormat;
    FPipelineDesc& ShadowCopy = Add(EScenePipeline::ShadowCopy, "Shadow pages copied", ShadowCode);
    ShadowCopy.Vertex = "CopyVertexMain";
    ShadowCopy.Fragment = "CopyFragmentMain";
    ShadowCopy.Depth = DepthFormat;
    ShadowCopy.bReplaceDepth = true;
    ShadowCopy.bAsksWind = false;

    FPipelineDesc& OutlineMask =
        Add(EScenePipeline::OutlineMask, "Outline mask", FShaderCode("OutlineMask", OutlineMaskSpirv, true));
    OutlineMask.Fragment = "FragmentMain";
    OutlineMask.Input = EVertexInput::Position;
    OutlineMask.Color = OutlineMaskFormat;
    OutlineMask.Blend = EBlend::Max;
}

void MVulkanScenePipelines::DescribeAir()
{
    static constexpr VkFormat Light = LightFormat;
    const FShaderCode Tables = FShaderCode("SkyTables", SkyTablesSpirv);
    AddFullScreen(EScenePipeline::SkyTransmittance, "Sky transmittance", Tables, Light).Fragment = "TransmittanceMain";
    AddFullScreen(EScenePipeline::SkyScattering, "Sky scattering", Tables, Light).Fragment = "ScatteringMain";
    AddFullScreen(EScenePipeline::SkyGroundLight, "Sky light on the ground", Tables, Light).Fragment =
        "GroundLightMain";
    AddFullScreen(EScenePipeline::SkyView, "Sky view", Tables, Light).Fragment = "SkyViewMain";
    AddCompute(EScenePipeline::SkyLight, "Sky light", FShaderCode("SkyLight", SkyLightSpirv), "SkyLightMain");
    AddFullScreen(EScenePipeline::Sky, "Sky", FShaderCode("Sky", SkySpirv), Light).Depth = DepthFormat;
    AddFullScreen(EScenePipeline::MilkyWay, "Milky Way", FShaderCode("MilkyWay", MilkyWaySpirv), Light);
    FPipelineDesc& Stars = AddFullScreen(EScenePipeline::Stars, "Stars", FShaderCode("Stars", StarsSpirv), Light);
    Stars.Depth = DepthFormat;
    Stars.Blend = EBlend::Add;

    const FShaderCode FogCode = FShaderCode("Fog", FogSpirv);
    AddFullScreen(EScenePipeline::FogMarch, "Light shafts", FogCode, FogShaftsFormat).Fragment = "MarchMain";
    AddFullScreen(EScenePipeline::FogSmooth, "Light shafts smoothed", FogCode, FogShaftsFormat).Fragment = "SmoothMain";
    FPipelineDesc& Fog = AddFullScreen(EScenePipeline::Fog, "Fog", FogCode, Light);
    Fog.Fragment = "FogMain";
    Fog.Blend = EBlend::Through;

    FPipelineDesc& Particles = AddFullScreen(EScenePipeline::Particles, "Particles", FShaderCode("Particles", ParticlesSpirv), Light);
    Particles.Blend = EBlend::Over;
    Particles.bStrip = true;

    const FShaderCode Clouds = FShaderCode("CloudMarch", CloudMarchSpirv);
    AddFullScreen(EScenePipeline::CloudNoise, "Clouds' noise", FShaderCode("CloudNoise", CloudNoiseSpirv), CloudNoiseFormat);
    AddFullScreen(EScenePipeline::CloudShadow, "Clouds' shadow", Clouds, CloudShadowFormat).Fragment = "ShadowMain";
    AddFullScreen(EScenePipeline::CloudMarch, "Clouds", Clouds, Light).Fragment = "MarchMain";
    AddFullScreen(EScenePipeline::CloudSmooth, "Clouds smoothed", Clouds, Light).Fragment = "SmoothMain";
}

FPipelineDesc& MVulkanScenePipelines::AddMesh(EScenePipeline Pipeline, const char* Label, const char* Fragment)
{
    FPipelineDesc& Desc = Add(Pipeline, Label, FShaderCode("Mesh", MeshSpirv, true));
    Desc.Fragment = Fragment;
    Desc.Input = EVertexInput::Mesh;
    Desc.Color = LightFormat;
    Desc.Depth = DepthFormat;
    return Desc;
}

void MVulkanScenePipelines::AddResolve(EScenePipeline Pipeline, EScenePipeline Graphs, const char* Label, const char* Fragment, VkFormat Second)
{
    for (const EScenePipeline Each : {Pipeline, Graphs})
    {
        FPipelineDesc& Desc = AddFullScreen(Each, Label, FShaderCode("Visibility", VisibilitySpirv, true), LightFormat);
        Desc.Vertex = "ResolveVertexMain";
        Desc.Fragment = Fragment;
        Desc.Second = Second;
        Desc.bHasGraphs = Each == Graphs;
    }
}
