#include "Rendering/Vulkan/MVulkanScenePipelines.h"

#include "Meshes/Data/FMeshData.h"
#include "Rendering/Library/FShaderLayout.h"
#include "Rendering/Library/FStarCatalog.h"
#include "Rendering/MInstanceScene.h"
#include "Rendering/Vulkan/Library/FVulkanPipelines.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

#include "Shaders/Bloom.layout.h"
#include "Shaders/Bloom.spv.h"
#include "Shaders/Cull.layout.h"
#include "Shaders/Cull.spv.h"
#include "Shaders/Exposure.layout.h"
#include "Shaders/Exposure.spv.h"
#include "Shaders/Fog.layout.h"
#include "Shaders/Fog.spv.h"
#include "Shaders/Grid.layout.h"
#include "Shaders/Grid.spv.h"
#include "Shaders/Hzb.layout.h"
#include "Shaders/Hzb.spv.h"
#include "Shaders/Mesh.layout.h"
#include "Shaders/Mesh.spv.h"
#include "Shaders/MilkyWay.spv.h"
#include "Shaders/Outline.layout.h"
#include "Shaders/Outline.spv.h"
#include "Shaders/OutlineMask.layout.h"
#include "Shaders/OutlineMask.spv.h"
#include "Shaders/Probe.layout.h"
#include "Shaders/Probe.spv.h"
#include "Shaders/Shadow.layout.h"
#include "Shaders/Shadow.spv.h"
#include "Shaders/Shapes.layout.h"
#include "Shaders/Shapes.spv.h"
#include "Shaders/Sky.layout.h"
#include "Shaders/Sky.spv.h"
#include "Shaders/SkyLight.layout.h"
#include "Shaders/SkyLight.spv.h"
#include "Shaders/SkyTables.layout.h"
#include "Shaders/SkyTables.spv.h"
#include "Shaders/Sprite.spv.h"
#include "Shaders/Stars.layout.h"
#include "Shaders/Stars.spv.h"
#include "Shaders/Tonemap.layout.h"
#include "Shaders/Tonemap.spv.h"

#include <cstddef>

// Each struct the scene's shaders read places its fields where those shaders do; a failure names the struct
static_assert(FShaderLayout::Matches<FSceneConstants>(MeshLayout, "FSceneConstants"));
static_assert(FShaderLayout::Matches<FCascadeConstants>(MeshLayout, "FCascade"));
static_assert(FShaderLayout::Matches<MInstanceScene::FPrimitive>(MeshLayout, "FPrimitive"));
static_assert(FShaderLayout::Matches<MInstanceScene::FSection>(MeshLayout, "FSection"));
static_assert(FShaderLayout::Matches<FDrawLight>(MeshLayout, "FLight"));
static_assert(FShaderLayout::Matches<FExposureState>(MeshLayout, "FExposure"));
static_assert(FShaderLayout::Matches<FMeshConstants>(MeshLayout, "FMeshConstants"));
static_assert(FShaderLayout::Matches<FGpuMaterial>(MeshLayout, "FMaterial"));
static_assert(FShaderLayout::Matches<FBatchDraw>(MeshLayout, "FBatchDraw"));
static_assert(FShaderLayout::Matches<MInstanceScene::FPrimitive>(CullLayout, "FPrimitive"));
static_assert(FShaderLayout::Matches<MInstanceScene::FSection>(CullLayout, "FSection"));
static_assert(FShaderLayout::Matches<FCullView>(CullLayout, "FCullView"));
static_assert(FShaderLayout::Matches<FDrawCommand>(CullLayout, "FDrawCommand"));
static_assert(FShaderLayout::Matches<FCullCounts>(CullLayout, "FCullCounts"));
static_assert(FShaderLayout::Matches<FBatchDraw>(CullLayout, "FBatchDraw"));
static_assert(FShaderLayout::Matches<FCullConstants>(CullLayout, "FCullConstants"));
static_assert(FShaderLayout::Matches<FOcclusion>(CullLayout, "FOcclusion"));
static_assert(FShaderLayout::Matches<FHzbConstants>(HzbLayout, "FHzbConstants"));
static_assert(FShaderLayout::Matches<MInstanceScene::FPrimitive>(ShadowLayout, "FPrimitive"));
static_assert(FShaderLayout::Matches<MInstanceScene::FSection>(ShadowLayout, "FSection"));
static_assert(FShaderLayout::Matches<FShadowConstants>(ShadowLayout, "FShadowConstants"));
static_assert(FShaderLayout::Matches<FGpuMaterial>(ShadowLayout, "FMaterial"));
static_assert(FShaderLayout::Matches<FTonemapConstants>(TonemapLayout, "FTonemapConstants"));
static_assert(FShaderLayout::Matches<FBloomConstants>(BloomLayout, "FBloomConstants"));
static_assert(FShaderLayout::Matches<FExposureConstants>(ExposureLayout, "FExposureConstants"));
static_assert(FShaderLayout::Matches<FProbeConstants>(ProbeLayout, "FProbeConstants"));
static_assert(FShaderLayout::Matches<FProbeResult>(ProbeLayout, "FProbeResult"));
static_assert(FShaderLayout::Matches<FShapeConstants>(ShapesLayout, "FShapeConstants"));
static_assert(FShaderLayout::Matches<MInstanceScene::FPrimitive>(OutlineMaskLayout, "FPrimitive"));
static_assert(FShaderLayout::Matches<MInstanceScene::FSection>(OutlineMaskLayout, "FSection"));
static_assert(FShaderLayout::Matches<FOutlineMaskConstants>(OutlineMaskLayout, "FOutlineMaskConstants"));
static_assert(FShaderLayout::Matches<FOutlineConstants>(OutlineLayout, "FOutlineConstants"));
static_assert(FShaderLayout::Matches<FGridConstants>(GridLayout, "FGridConstants"));
static_assert(FShaderLayout::Matches<FSkyTableConstants>(SkyTablesLayout, "FSkyTableConstants"));
static_assert(FShaderLayout::Matches<FSkyLightConstants>(SkyLightLayout, "FSkyLightConstants"));
static_assert(FShaderLayout::Matches<FSceneConstants>(SkyLightLayout, "FSceneConstants"));
static_assert(FShaderLayout::Matches<FSkyConstants>(SkyLayout, "FSkyConstants"));
static_assert(FShaderLayout::Matches<FSceneConstants>(SkyLayout, "FSceneConstants"));
static_assert(FShaderLayout::Matches<FStarConstants>(StarsLayout, "FStarConstants"));
static_assert(FShaderLayout::Matches<FStarCatalog::FStar>(StarsLayout, "FStar"));
static_assert(FShaderLayout::Matches<FSceneConstants>(StarsLayout, "FSceneConstants"));
static_assert(FShaderLayout::Matches<FFogConstants>(FogLayout, "FFogConstants"));
static_assert(FShaderLayout::Matches<FSceneConstants>(FogLayout, "FSceneConstants"));

TResult<TUniquePtr<MVulkanScenePipelines>> MVulkanScenePipelines::Create(MVulkanDevice& InDevice)
{
    TUniquePtr<MVulkanScenePipelines> Pipelines(new MVulkanScenePipelines(InDevice));
    ENGINE_RETURN_IF_ERROR(Pipelines->CreateAll());
    return Pipelines;
}

MVulkanScenePipelines::MVulkanScenePipelines(MVulkanDevice& InDevice)
    : Device(InDevice)
{
}

MVulkanScenePipelines::~MVulkanScenePipelines()
{
    const VkDevice Handle = Device.GetDevice();
    for (const VkPipeline Pipeline : Handles)
    {
        vkDestroyPipeline(Handle, Pipeline, nullptr);
    }
    vkDestroyPipelineLayout(Handle, Layout, nullptr);
}

void MVulkanScenePipelines::Bind(VkCommandBuffer Commands, EScenePipeline Pipeline) const
{
    const int32 Index = static_cast<int32>(Pipeline);
    const VkPipelineBindPoint BindPoint =
        Descs[Index].Compute != nullptr ? VK_PIPELINE_BIND_POINT_COMPUTE : VK_PIPELINE_BIND_POINT_GRAPHICS;
    const VkDescriptorSet TextureSet = Device.GetTextureSet();
    vkCmdBindPipeline(Commands, BindPoint, Handles[Index]);
    vkCmdBindDescriptorSets(Commands, BindPoint, Layout, 0, 1, &TextureSet, 0, nullptr);
}

void MVulkanScenePipelines::PushConstants(VkCommandBuffer Commands, const void* Constants, uint32 Bytes) const
{
    vkCmdPushConstants(Commands, Layout, PushStages, 0, Bytes, Constants);
}

TResult<void> MVulkanScenePipelines::Reload(FStringView Name, TArrayView<const uint32> Spirv)
{
    // Every pipeline of the file is made again, and all of them change, or none
    TArray<int32> Matching;
    TArray<VkPipeline> Created;
    TResult<void> Result;
    for (int32 Index = 0; Index < static_cast<int32>(EScenePipeline::Count); ++Index)
    {
        if (FStringView(Descs[Index].Shader) != Name)
        {
            continue;
        }
        TResult<VkPipeline> Made = FVulkanPipelines::Create(Device, Descs[Index], Spirv, Layout);
        if (Made.IsError())
        {
            Result = Made.GetError();
            break;
        }
        Matching.Add(Index);
        Created.Add(Made.GetValue());
    }
    const VkDevice Handle = Device.GetDevice();
    if (Result.IsError())
    {
        for (const VkPipeline Pipeline : Created)
        {
            vkDestroyPipeline(Handle, Pipeline, nullptr);
        }
        return Result;
    }
    if (Matching.IsEmpty())
    {
        return MakeError("No pipeline uses the shader {}.", Name);
    }
    vkDeviceWaitIdle(Handle);
    for (int32 Made = 0; Made < Matching.Num(); ++Made)
    {
        vkDestroyPipeline(Handle, Handles[Matching[Made]], nullptr);
        Handles[Matching[Made]] = Created[Made];
    }
    return {};
}

TResult<void> MVulkanScenePipelines::CreateAll()
{
    const VkDescriptorSetLayout TextureLayout = Device.GetTextureLayout();
    const VkPushConstantRange PushRange{.stageFlags = PushStages, .offset = 0, .size = PushConstantBytes};
    const VkPipelineLayoutCreateInfo LayoutInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &TextureLayout,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &PushRange,
    };
    if (vkCreatePipelineLayout(Device.GetDevice(), &LayoutInfo, nullptr, &Layout) != VK_SUCCESS)
    {
        return MakeError("Cannot create the 3D pipelines' layout.");
    }
    static_assert(FitPushConstants<FMeshConstants, FShadowConstants, FCullConstants, FHzbConstants, FTonemapConstants,
        FShapeConstants, FBloomConstants, FExposureConstants, FProbeConstants, FOutlineMaskConstants,
        FOutlineConstants, FGridConstants, FSkyTableConstants, FSkyLightConstants, FSkyConstants, FStarConstants,
        FFogConstants>);

    // clang-format off
    static constexpr VkFormat Light = LightFormat;
    static constexpr VkFormat Depth = DepthFormat;
    static constexpr VkFormat Target = MVulkanFrames::ColorFormat;
    static constexpr EVertexInput MeshInput = EVertexInput::Mesh;
    const auto Set = [this](EScenePipeline Pipeline, const FPipelineDesc& Desc)
    {
        Descs[static_cast<int32>(Pipeline)] = Desc;
    };
    Set(EScenePipeline::Mesh, {.Shader = "Mesh", .Spirv = MeshSpirv, .Vertex = "VertexMain",
        .Fragment = "FragmentMain", .Input = MeshInput, .Color = Light, .Depth = Depth, .Label = "Meshes"});
    Set(EScenePipeline::MaskedMesh, {.Shader = "Mesh", .Spirv = MeshSpirv, .Vertex = "VertexMain",
        .Fragment = "MaskedMain", .Input = MeshInput, .Color = Light, .Depth = Depth, .Label = "Masked meshes"});
    Set(EScenePipeline::Shadow, {.Shader = "Shadow", .Spirv = ShadowSpirv, .Vertex = "VertexMain",
        .Input = EVertexInput::Position, .Depth = Depth, .Label = "Shadows"});
    Set(EScenePipeline::MaskedShadow, {.Shader = "Shadow", .Spirv = ShadowSpirv, .Vertex = "MaskedVertexMain",
        .Fragment = "MaskedFragmentMain", .Input = MeshInput, .Depth = Depth, .Label = "Cut-out shadows"});
    Set(EScenePipeline::MeshDebug, {.Shader = "Mesh", .Spirv = MeshSpirv, .Vertex = "VertexMain",
        .Fragment = "FragmentDebug", .Input = MeshInput, .Color = Light, .Depth = Depth,
        .Label = "Meshes in a view mode"});
    Set(EScenePipeline::MeshWire, {.Shader = "Mesh", .Spirv = MeshSpirv, .Vertex = "VertexMain",
        .Fragment = "FragmentDebug", .Input = MeshInput, .Color = Light, .Depth = Depth, .bWire = true,
        .Label = "Meshes' edges"});
    Set(EScenePipeline::MeshComplexity, {.Shader = "Mesh", .Spirv = MeshSpirv, .Vertex = "VertexMain",
        .Fragment = "FragmentDebug", .Input = MeshInput, .Color = Light, .Depth = Depth, .Blend = EBlend::Add,
        .bDepthTest = false, .Label = "Meshes' layers"});
    Set(EScenePipeline::Tonemap, {.Shader = "Tonemap", .Spirv = TonemapSpirv, .Vertex = "VertexMain",
        .Fragment = "FragmentMain", .Color = Target, .Blend = EBlend::Over, .Label = "Tonemap"});
    Set(EScenePipeline::Downsample, {.Shader = "Bloom", .Spirv = BloomSpirv, .Vertex = "VertexMain",
        .Fragment = "DownsampleMain", .Color = Light, .Label = "Bloom down"});
    Set(EScenePipeline::Upsample, {.Shader = "Bloom", .Spirv = BloomSpirv, .Vertex = "VertexMain",
        .Fragment = "UpsampleMain", .Color = Light, .Blend = EBlend::Add, .Label = "Bloom up"});
    Set(EScenePipeline::Cull, {.Shader = "Cull", .Spirv = CullSpirv, .Compute = "CullMain", .Label = "Culling"});
    Set(EScenePipeline::Hzb, {.Shader = "Hzb", .Spirv = HzbSpirv, .Compute = "HzbMain", .Label = "Depth pyramid"});
    Set(EScenePipeline::Exposure, {.Shader = "Exposure", .Spirv = ExposureSpirv, .Compute = "MeasureMain",
        .Label = "Exposure"});
    Set(EScenePipeline::Probe, {.Shader = "Probe", .Spirv = ProbeSpirv, .Compute = "ProbeMain", .Label = "Probe"});
    Set(EScenePipeline::Shapes, {.Shader = "Shapes", .Spirv = ShapesSpirv, .Vertex = "VertexMain",
        .Fragment = "FragmentMain", .Color = Target, .Blend = EBlend::Over, .Label = "Shapes"});
    Set(EScenePipeline::OutlineMask, {.Shader = "OutlineMask", .Spirv = OutlineMaskSpirv, .Vertex = "VertexMain",
        .Fragment = "FragmentMain", .Input = EVertexInput::Position, .Color = OutlineMaskFormat, .Blend = EBlend::Max,
        .Label = "Outline mask"});
    Set(EScenePipeline::Outline, {.Shader = "Outline", .Spirv = OutlineSpirv, .Vertex = "VertexMain",
        .Fragment = "FragmentMain", .Color = Target, .Blend = EBlend::Over, .Label = "Outline"});
    Set(EScenePipeline::Grid, {.Shader = "Grid", .Spirv = GridSpirv, .Vertex = "VertexMain",
        .Fragment = "FragmentMain", .Color = Target, .Blend = EBlend::Over, .Label = "Grid"});
    Set(EScenePipeline::SkyTransmittance, {.Shader = "SkyTables", .Spirv = SkyTablesSpirv, .Vertex = "VertexMain",
        .Fragment = "TransmittanceMain", .Color = Light, .Label = "Sky transmittance"});
    Set(EScenePipeline::SkyScattering, {.Shader = "SkyTables", .Spirv = SkyTablesSpirv, .Vertex = "VertexMain",
        .Fragment = "ScatteringMain", .Color = Light, .Label = "Sky scattering"});
    Set(EScenePipeline::SkyGroundLight, {.Shader = "SkyTables", .Spirv = SkyTablesSpirv, .Vertex = "VertexMain",
        .Fragment = "GroundLightMain", .Color = Light, .Label = "Sky light on the ground"});
    Set(EScenePipeline::SkyView, {.Shader = "SkyTables", .Spirv = SkyTablesSpirv, .Vertex = "VertexMain",
        .Fragment = "SkyViewMain", .Color = Light, .Label = "Sky view"});
    Set(EScenePipeline::SkyLight, {.Shader = "SkyLight", .Spirv = SkyLightSpirv, .Compute = "SkyLightMain",
        .Label = "Sky light"});
    Set(EScenePipeline::Sky, {.Shader = "Sky", .Spirv = SkySpirv, .Vertex = "VertexMain",
        .Fragment = "FragmentMain", .Color = Light, .Depth = Depth, .Label = "Sky"});
    Set(EScenePipeline::MilkyWay, {.Shader = "MilkyWay", .Spirv = MilkyWaySpirv, .Vertex = "VertexMain",
        .Fragment = "FragmentMain", .Color = Light, .Label = "Milky Way"});
    Set(EScenePipeline::Stars, {.Shader = "Stars", .Spirv = StarsSpirv, .Vertex = "VertexMain",
        .Fragment = "FragmentMain", .Color = Light, .Depth = Depth, .Blend = EBlend::Add, .Label = "Stars"});
    Set(EScenePipeline::FogMarch, {.Shader = "Fog", .Spirv = FogSpirv, .Vertex = "VertexMain",
        .Fragment = "MarchMain", .Color = FogShaftsFormat, .Label = "Light shafts"});
    Set(EScenePipeline::FogSmooth, {.Shader = "Fog", .Spirv = FogSpirv, .Vertex = "VertexMain",
        .Fragment = "SmoothMain", .Color = FogShaftsFormat, .Label = "Light shafts smoothed"});
    Set(EScenePipeline::Fog, {.Shader = "Fog", .Spirv = FogSpirv, .Vertex = "VertexMain",
        .Fragment = "FogMain", .Color = Light, .Blend = EBlend::Through, .Label = "Fog"});
    Set(EScenePipeline::Sprites, {.Shader = "Sprite", .Spirv = SpriteSpirv, .Vertex = "VertexMain",
        .Fragment = "FragmentMain", .Input = EVertexInput::Sprite, .Color = Target, .Blend = EBlend::AlphaOver,
        .Label = "Sprites"});
    Set(EScenePipeline::SpriteLayers, {.Shader = "Sprite", .Spirv = SpriteSpirv, .Vertex = "VertexMain",
        .Fragment = "FragmentLayers", .Input = EVertexInput::Sprite, .Color = Target, .Blend = EBlend::AlphaAdd,
        .Label = "Sprites' layers"});
    // clang-format on
    for (int32 Index = 0; Index < static_cast<int32>(EScenePipeline::Count); ++Index)
    {
        TResult<VkPipeline> Made = FVulkanPipelines::Create(Device, Descs[Index], Descs[Index].Spirv, Layout);
        ENGINE_RETURN_IF_ERROR(Made);
        Handles[Index] = Made.GetValue();
    }
    return {};
}
