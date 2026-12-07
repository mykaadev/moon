#include "Rendering/Vulkan/MVulkanScenePipelines.h"

#include "Meshes/Data/FMeshData.h"
#include "Rendering/Library/FShaderLayout.h"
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
#include "Shaders/Hzb.layout.h"
#include "Shaders/Hzb.spv.h"
#include "Shaders/Mesh.layout.h"
#include "Shaders/Mesh.spv.h"
#include "Shaders/Probe.layout.h"
#include "Shaders/Probe.spv.h"
#include "Shaders/Shadow.layout.h"
#include "Shaders/Shadow.spv.h"
#include "Shaders/Shapes.layout.h"
#include "Shaders/Shapes.spv.h"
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

TResult<TUniquePtr<MVulkanScenePipelines>> MVulkanScenePipelines::Create(MVulkanDevice& InDevice)
{
    TUniquePtr<MVulkanScenePipelines> Pipelines(new MVulkanScenePipelines(InDevice));
    if (const TResult<void> Result = Pipelines->CreateAll(); Result.IsError())
    {
        return Result.GetError();
    }
    return Pipelines;
}

MVulkanScenePipelines::MVulkanScenePipelines(MVulkanDevice& InDevice)
    : Device(InDevice)
{
}

MVulkanScenePipelines::~MVulkanScenePipelines()
{
    const VkDevice Handle = Device.GetDevice();
    for (const FPipeline& Pipeline : Pipelines)
    {
        vkDestroyPipeline(Handle, Pipeline.Handle, nullptr);
    }
    vkDestroyPipelineLayout(Handle, Layout, nullptr);
}

void MVulkanScenePipelines::Bind(VkCommandBuffer Commands, EScenePipeline Pipeline) const
{
    const FPipeline& Bound = Get(Pipeline);
    const VkPipelineBindPoint BindPoint =
        Bound.Compute != nullptr ? VK_PIPELINE_BIND_POINT_COMPUTE : VK_PIPELINE_BIND_POINT_GRAPHICS;
    const VkDescriptorSet TextureSet = Device.GetTextureSet();
    vkCmdBindPipeline(Commands, BindPoint, Bound.Handle);
    vkCmdBindDescriptorSets(Commands, BindPoint, Layout, 0, 1, &TextureSet, 0, nullptr);
}

void MVulkanScenePipelines::PushConstants(VkCommandBuffer Commands, const void* Constants, uint32 Bytes) const
{
    vkCmdPushConstants(Commands, Layout, PushStages, 0, Bytes, Constants);
}

TResult<void> MVulkanScenePipelines::Reload(FStringView Name, TArrayView<const uint32> Spirv)
{
    // Every pipeline of the file is made again, and all of them change, or none
    TArray<FPipeline*> Matching;
    TArray<VkPipeline> Created;
    TResult<void> Result;
    for (FPipeline& Pipeline : Pipelines)
    {
        if (FStringView(Pipeline.Shader) != Name)
        {
            continue;
        }
        TResult<VkPipeline> Made = CreatePipeline(Pipeline, Spirv);
        if (Made.IsError())
        {
            Result = Made.GetError();
            break;
        }
        Matching.Add(&Pipeline);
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
    for (int32 Index = 0; Index < Matching.Num(); ++Index)
    {
        vkDestroyPipeline(Handle, Matching[Index]->Handle, nullptr);
        Matching[Index]->Handle = Created[Index];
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
    static_assert(sizeof(FMeshConstants) <= PushConstantBytes && sizeof(FShadowConstants) <= PushConstantBytes
            && sizeof(FCullConstants) <= PushConstantBytes && sizeof(FHzbConstants) <= PushConstantBytes
            && sizeof(FTonemapConstants) <= PushConstantBytes && sizeof(FShapeConstants) <= PushConstantBytes
            && sizeof(FBloomConstants) <= PushConstantBytes && sizeof(FExposureConstants) <= PushConstantBytes
            && sizeof(FProbeConstants) <= PushConstantBytes,
        "Push constants fit the layout");

    // clang-format off
    static constexpr VkFormat Light = LightFormat;
    static constexpr VkFormat Depth = DepthFormat;
    static constexpr VkFormat Target = MVulkanFrames::ColorFormat;
    Get(EScenePipeline::Mesh) = {.Shader = "Mesh", .Vertex = "VertexMain", .Fragment = "FragmentMain",
        .Input = EVertexInput::Mesh, .Color = Light, .Depth = Depth, .Label = "Meshes"};
    Get(EScenePipeline::MaskedMesh) = {.Shader = "Mesh", .Vertex = "VertexMain", .Fragment = "MaskedMain",
        .Input = EVertexInput::Mesh, .Color = Light, .Depth = Depth, .Label = "Masked meshes"};
    Get(EScenePipeline::Shadow) = {.Shader = "Shadow", .Vertex = "VertexMain",
        .Input = EVertexInput::Position, .Depth = Depth, .Label = "Shadows"};
    Get(EScenePipeline::MaskedShadow) = {.Shader = "Shadow", .Vertex = "MaskedVertexMain",
        .Fragment = "MaskedFragmentMain", .Input = EVertexInput::Mesh, .Depth = Depth, .Label = "Cut-out shadows"};
    Get(EScenePipeline::MeshDebug) = {.Shader = "Mesh", .Vertex = "VertexMain", .Fragment = "FragmentDebug",
        .Input = EVertexInput::Mesh, .Color = Light, .Depth = Depth, .Label = "Meshes in a view mode"};
    Get(EScenePipeline::MeshWire) = {.Shader = "Mesh", .Vertex = "VertexMain", .Fragment = "FragmentDebug",
        .Input = EVertexInput::Mesh, .Color = Light, .Depth = Depth, .bWire = true, .Label = "Meshes' edges"};
    Get(EScenePipeline::MeshComplexity) = {.Shader = "Mesh", .Vertex = "VertexMain", .Fragment = "FragmentDebug",
        .Input = EVertexInput::Mesh, .Color = Light, .Depth = Depth, .Blend = EBlend::Add, .bDepthTest = false,
        .Label = "Meshes' layers"};
    Get(EScenePipeline::Tonemap) = {.Shader = "Tonemap", .Vertex = "VertexMain", .Fragment = "FragmentMain",
        .Color = Target, .Blend = EBlend::Over, .Label = "Tonemap"};
    Get(EScenePipeline::Downsample) = {.Shader = "Bloom", .Vertex = "VertexMain",
        .Fragment = "DownsampleMain", .Color = Light, .Label = "Bloom down"};
    Get(EScenePipeline::Upsample) = {.Shader = "Bloom", .Vertex = "VertexMain", .Fragment = "UpsampleMain",
        .Color = Light, .Blend = EBlend::Add, .Label = "Bloom up"};
    Get(EScenePipeline::Cull) = {.Shader = "Cull", .Compute = "CullMain", .Label = "Culling"};
    Get(EScenePipeline::Hzb) = {.Shader = "Hzb", .Compute = "HzbMain", .Label = "Depth pyramid"};
    Get(EScenePipeline::Exposure) = {.Shader = "Exposure", .Compute = "MeasureMain", .Label = "Exposure"};
    Get(EScenePipeline::Probe) = {.Shader = "Probe", .Compute = "ProbeMain", .Label = "Probe"};
    Get(EScenePipeline::Shapes) = {.Shader = "Shapes", .Vertex = "VertexMain", .Fragment = "FragmentMain",
        .Color = Target, .Blend = EBlend::Over, .Label = "Shapes"};
    // clang-format on

    // Each shader file built into the program makes its pipelines as a reload would
    struct FShader final
    {
        /** The file's name */
        FStringView Name;

        /** Its SPIR-V */
        TArrayView<const uint32> Spirv;
    };
    const FShader Shaders[] = {
        {"Mesh", MeshSpirv},
        {"Shadow", ShadowSpirv},
        {"Tonemap", TonemapSpirv},
        {"Bloom", BloomSpirv},
        {"Cull", CullSpirv},
        {"Hzb", HzbSpirv},
        {"Exposure", ExposureSpirv},
        {"Probe", ProbeSpirv},
        {"Shapes", ShapesSpirv},
    };
    for (const FShader& Shader : Shaders)
    {
        if (const TResult<void> Result = Reload(Shader.Name, Shader.Spirv); Result.IsError())
        {
            return Result;
        }
    }
    return {};
}

TResult<VkPipeline> MVulkanScenePipelines::CreatePipeline(
    const FPipeline& Pipeline, TArrayView<const uint32> Spirv) const
{
    if (Pipeline.Compute != nullptr)
    {
        return FVulkanPipelines::CreateCompute(Device, Spirv, Pipeline.Compute, Layout, Pipeline.Label);
    }
    return CreateGraphicsPipeline(Pipeline, Spirv);
}

TResult<VkPipeline> MVulkanScenePipelines::CreateGraphicsPipeline(
    const FPipeline& Pipeline, TArrayView<const uint32> Spirv) const
{
    // A mesh's vertex: the position from the stream of positions, then normal, texture point and
    // tangent from the stream beside it; depth reads the positions alone
    const VkVertexInputBindingDescription Bindings[] = {
        {.binding = 0, .stride = static_cast<uint32>(sizeof(FVector)), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX},
        {.binding = 1,
            .stride = static_cast<uint32>(sizeof(FMeshAttributes)),
            .inputRate = VK_VERTEX_INPUT_RATE_VERTEX},
    };
    const VkVertexInputAttributeDescription Attributes[] = {
        {.location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = 0},
        {.location = 1,
            .binding = 1,
            .format = VK_FORMAT_R32G32B32_SFLOAT,
            .offset = offsetof(FMeshAttributes, Normal)},
        {.location = 2,
            .binding = 1,
            .format = VK_FORMAT_R32G32_SFLOAT,
            .offset = offsetof(FMeshAttributes, TextureCoordinate)},
        {.location = 3,
            .binding = 1,
            .format = VK_FORMAT_R32G32B32A32_SFLOAT,
            .offset = offsetof(FMeshAttributes, Tangent)},
    };
    static_assert(offsetof(FMeshAttributes, TangentSign) == offsetof(FMeshAttributes, Tangent) + sizeof(FVector),
        "The tangent and its sign are read as one float4");
    const bool bMesh = Pipeline.Input == EVertexInput::Mesh;
    const int32 Streams = bMesh ? 2 : (Pipeline.Input == EVertexInput::Position ? 1 : 0);
    const int32 Inputs = bMesh ? 4 : Streams;

    // Premultiplied over keeps what is there by one minus alpha; added keeps all of it
    const bool bBlend = Pipeline.Blend != EBlend::None;
    const VkBlendFactor Kept =
        Pipeline.Blend == EBlend::Over ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ONE;
    const VkPipelineColorBlendAttachmentState Blending{
        .blendEnable = bBlend,
        .srcColorBlendFactor = bBlend ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_ZERO,
        .dstColorBlendFactor = bBlend ? Kept : VK_BLEND_FACTOR_ZERO,
        .colorBlendOp = VK_BLEND_OP_ADD,
        .srcAlphaBlendFactor = bBlend ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_ZERO,
        .dstAlphaBlendFactor = bBlend ? Kept : VK_BLEND_FACTOR_ZERO,
        .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask =
            VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };

    // Both sides drawn: the mesh shader turns the normal of a back face around. Turning glTF into the
    // engine's axes mirrors it, and the view mirrors it again, so a glTF front face stays counterclockwise.
    // Lit meshes set which faces they cull, and which way front faces wind, per run of draws
    const FGraphicsPipelineDesc Desc{
        .Spirv = Spirv,
        .Vertex = Pipeline.Vertex,
        .Fragment = Pipeline.Fragment,
        .Bindings = TArrayView<const VkVertexInputBindingDescription>(Bindings, Streams),
        .Attributes = TArrayView<const VkVertexInputAttributeDescription>(Attributes, Inputs),
        .Blend = Blending,
        .Color = Pipeline.Color,
        .Depth = Pipeline.Depth,
        .bDepthTest = Pipeline.Depth != VK_FORMAT_UNDEFINED && Pipeline.bDepthTest,
        .bWire = Pipeline.bWire,
        .bDynamicFaces = bMesh,
        .Layout = Layout,
    };
    return FVulkanPipelines::CreateGraphics(Device, Desc, Pipeline.Label);
}
