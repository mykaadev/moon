#include "Rendering/Vulkan/Library/FVulkanPipelines.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"
#include "Rendering/Vulkan/MVulkanDevice.h"

#include <cstddef>

TResult<VkPipeline> FVulkanPipelines::Create(
    const MVulkanDevice& Device, const FPipelineDesc& Desc, TArrayView<const uint32> Spirv, VkPipelineLayout Layout)
{
    if (Desc.Compute != nullptr)
    {
        return CreateCompute(Device, Desc, Spirv, Layout);
    }
    return CreateGraphics(Device, Desc, Spirv, Layout);
}

TResult<VkPipeline> FVulkanPipelines::CreateGraphics(
    const MVulkanDevice& Device, const FPipelineDesc& Desc, TArrayView<const uint32> Spirv, VkPipelineLayout Layout)
{
    const TResult<VkShaderModule> Module = CreateModule(Device, Spirv, Desc.Label);
    ENGINE_RETURN_IF_ERROR(Module);
    const VkPipelineShaderStageCreateInfo Stages[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_VERTEX_BIT,
            .module = Module.GetValue(),
            .pName = Desc.Vertex},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
            .module = Module.GetValue(),
            .pName = Desc.Fragment},
    };

    // A mesh's vertex: the position from the stream of positions, then normal, texture point and tangent from the
    // stream beside it; depth reads the positions alone. A sprite's vertex is one stream
    const VkVertexInputBindingDescription MeshBindings[] = {
        {.binding = 0, .stride = static_cast<uint32>(sizeof(FVector)), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX},
        {.binding = 1, .stride = sizeof(FMeshAttributes), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX},
    };
    const VkVertexInputAttributeDescription MeshAttributes[] = {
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
    const VkVertexInputBindingDescription SpriteBinding{
        .binding = 0, .stride = sizeof(FDrawVertex), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription SpriteAttributes[] = {
        {.location = 0, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(FDrawVertex, Position)},
        {.location = 1,
            .binding = 0,
            .format = VK_FORMAT_R32G32_SFLOAT,
            .offset = offsetof(FDrawVertex, TextureCoordinate)},
        {.location = 2, .binding = 0, .format = VK_FORMAT_R8G8B8A8_UNORM, .offset = offsetof(FDrawVertex, Color)},
        {.location = 3, .binding = 0, .format = VK_FORMAT_R32_UINT, .offset = offsetof(FDrawVertex, Texture)},
    };
    const bool bSprite = Desc.Input == EVertexInput::Sprite;
    const bool bMesh = Desc.Input == EVertexInput::Mesh;
    const uint32 Streams = bMesh ? 2u : (Desc.Input == EVertexInput::None ? 0u : 1u);
    const uint32 Inputs = bMesh || bSprite ? 4u : Streams;
    const VkPipelineVertexInputStateCreateInfo VertexInput{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = Streams,
        .pVertexBindingDescriptions = bSprite ? &SpriteBinding : MeshBindings,
        .vertexAttributeDescriptionCount = Inputs,
        .pVertexAttributeDescriptions = bSprite ? SpriteAttributes : MeshAttributes,
    };
    const VkPipelineInputAssemblyStateCreateInfo Assembly{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    const VkPipelineViewportStateCreateInfo ViewportState{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1};
    // Both sides drawn: the mesh shader turns the normal of a back face around. Turning glTF into the engine's axes
    // mirrors it, and the view mirrors it again, so a glTF front face stays counterclockwise. Meshes set which faces
    // they cull, and which way front faces wind, per run of draws
    const VkPipelineRasterizationStateCreateInfo Rasterization{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = Desc.bWire ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_NONE,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .lineWidth = 1.0f,
    };
    const VkPipelineMultisampleStateCreateInfo Multisample{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
    const VkPipelineDepthStencilStateCreateInfo DepthState{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = Desc.Depth != VK_FORMAT_UNDEFINED && Desc.bDepthTest,
        .depthWriteEnable = Desc.Depth != VK_FORMAT_UNDEFINED && Desc.bDepthTest,
        .depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL,
    };
    const bool bColor = Desc.Color != VK_FORMAT_UNDEFINED;
    const VkPipelineColorBlendAttachmentState Blend = GetBlend(Desc.Blend);
    const VkPipelineColorBlendStateCreateInfo BlendState{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = bColor ? 1u : 0u,
        .pAttachments = &Blend};
    const VkDynamicState DynamicStates[] = {
        VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_CULL_MODE, VK_DYNAMIC_STATE_FRONT_FACE};
    const VkPipelineDynamicStateCreateInfo Dynamic{.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = bMesh ? 4u : 2u,
        .pDynamicStates = DynamicStates};
    const VkPipelineRenderingCreateInfo RenderingInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = bColor ? 1u : 0u,
        .pColorAttachmentFormats = &Desc.Color,
        .depthAttachmentFormat = Desc.Depth,
    };
    const VkGraphicsPipelineCreateInfo PipelineInfo{
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &RenderingInfo,
        .stageCount = Desc.Fragment != nullptr ? 2u : 1u,
        .pStages = Stages,
        .pVertexInputState = &VertexInput,
        .pInputAssemblyState = &Assembly,
        .pViewportState = &ViewportState,
        .pRasterizationState = &Rasterization,
        .pMultisampleState = &Multisample,
        .pDepthStencilState = &DepthState,
        .pColorBlendState = &BlendState,
        .pDynamicState = &Dynamic,
        .layout = Layout,
    };
    VkPipeline Created = VK_NULL_HANDLE;
    const VkResult Result =
        vkCreateGraphicsPipelines(Device.GetDevice(), VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Created);
    vkDestroyShaderModule(Device.GetDevice(), Module.GetValue(), nullptr);
    return Finish(Device, Result, Created, Desc.Label);
}

TResult<VkPipeline> FVulkanPipelines::CreateCompute(
    const MVulkanDevice& Device, const FPipelineDesc& Desc, TArrayView<const uint32> Spirv, VkPipelineLayout Layout)
{
    const TResult<VkShaderModule> Module = CreateModule(Device, Spirv, Desc.Label);
    ENGINE_RETURN_IF_ERROR(Module);
    const VkComputePipelineCreateInfo PipelineInfo{
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT,
            .module = Module.GetValue(),
            .pName = Desc.Compute},
        .layout = Layout,
    };
    VkPipeline Created = VK_NULL_HANDLE;
    const VkResult Result =
        vkCreateComputePipelines(Device.GetDevice(), VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Created);
    vkDestroyShaderModule(Device.GetDevice(), Module.GetValue(), nullptr);
    return Finish(Device, Result, Created, Desc.Label);
}

VkPipelineColorBlendAttachmentState FVulkanPipelines::GetBlend(EBlend Blend)
{
    // The color is scaled by one, or by its alpha with straight alpha; what is there is kept by one minus alpha when
    // drawn over, whole when added, and by the second color when seen through. Alpha itself goes over in every other case
    const bool bBlend = Blend != EBlend::None;
    const bool bThrough = Blend == EBlend::Through;
    const bool bStraight = Blend == EBlend::AlphaOver || Blend == EBlend::AlphaAdd;
    const bool bAdd = Blend == EBlend::Add || Blend == EBlend::AlphaAdd;
    const VkBlendFactor Source = bStraight ? VK_BLEND_FACTOR_SRC_ALPHA : VK_BLEND_FACTOR_ONE;
    const VkBlendFactor KeptColor = bAdd ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    const VkBlendFactor Kept = bThrough ? VK_BLEND_FACTOR_SRC1_COLOR : KeptColor;
    const VkBlendFactor KeptAlpha = Blend == EBlend::Add ? VK_BLEND_FACTOR_ONE
        : bThrough                                       ? VK_BLEND_FACTOR_SRC1_ALPHA
                                                         : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    return {
        .blendEnable = bBlend,
        .srcColorBlendFactor = bBlend ? Source : VK_BLEND_FACTOR_ZERO,
        .dstColorBlendFactor = bBlend ? Kept : VK_BLEND_FACTOR_ZERO,
        .colorBlendOp = Blend == EBlend::Max ? VK_BLEND_OP_MAX : VK_BLEND_OP_ADD,
        .srcAlphaBlendFactor = bBlend ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_ZERO,
        .dstAlphaBlendFactor = bBlend ? KeptAlpha : VK_BLEND_FACTOR_ZERO,
        .alphaBlendOp = Blend == EBlend::Max ? VK_BLEND_OP_MAX : VK_BLEND_OP_ADD,
        .colorWriteMask =
            VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };
}

void FVulkanPipelines::BeginRendering(VkCommandBuffer Commands, VkRect2D Area, VkImageView Color, VkImageView Depth,
    VkAttachmentLoadOp Load, const VkClearColorValue& Clear)
{
    const VkRenderingAttachmentInfo ColorAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Color,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = Load,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.color = Clear},
    };
    const VkRenderingAttachmentInfo DepthAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Depth,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        .loadOp = Load,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.depthStencil = {0.0f, 0}},
    };
    const VkRenderingInfo Rendering{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = Area,
        .layerCount = 1,
        .colorAttachmentCount = Color != VK_NULL_HANDLE ? 1u : 0u,
        .pColorAttachments = Color != VK_NULL_HANDLE ? &ColorAttachment : nullptr,
        .pDepthAttachment = Depth != VK_NULL_HANDLE ? &DepthAttachment : nullptr,
    };
    vkCmdBeginRendering(Commands, &Rendering);
}

TResult<VkShaderModule> FVulkanPipelines::CreateModule(
    const MVulkanDevice& Device, TArrayView<const uint32> Spirv, FStringView Label)
{
    const VkShaderModuleCreateInfo ModuleInfo{
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = static_cast<size_t>(Spirv.Num()) * sizeof(uint32),
        .pCode = Spirv.GetData(),
    };
    VkShaderModule Module = VK_NULL_HANDLE;
    if (vkCreateShaderModule(Device.GetDevice(), &ModuleInfo, nullptr, &Module) != VK_SUCCESS)
    {
        return MakeError("Cannot load the shader of the pipeline '{}'.", Label);
    }
    return Module;
}

TResult<VkPipeline> FVulkanPipelines::Finish(
    const MVulkanDevice& Device, VkResult Result, VkPipeline Created, FStringView Label)
{
    if (Result != VK_SUCCESS)
    {
        return MakeError("Cannot create the pipeline '{}': Vulkan error {}.", Label, static_cast<int32>(Result));
    }
    Device.SetName(VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<uint64>(Created), Label);
    return Created;
}
