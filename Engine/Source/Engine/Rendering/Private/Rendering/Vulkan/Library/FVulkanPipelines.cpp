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
        GetStage(VK_SHADER_STAGE_VERTEX_BIT, Module.GetValue(), Desc.Vertex),
        GetStage(VK_SHADER_STAGE_FRAGMENT_BIT, Module.GetValue(), Desc.Fragment),
    };
    const VkPipelineVertexInputStateCreateInfo VertexInput = GetVertexInput(Desc.Input);
    VkPipelineInputAssemblyStateCreateInfo Assembly;
    Assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    Assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo ViewportState;
    ViewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    ViewportState.viewportCount = 1;
    ViewportState.scissorCount = 1;

    // Both sides drawn: the mesh shader turns the normal of a back face around. Turning glTF into the engine's axes
    // mirrors it, and the view mirrors it again, so a glTF front face stays counterclockwise. Meshes set which faces
    // they cull, and which way front faces wind, per run of draws
    VkPipelineRasterizationStateCreateInfo Rasterization;
    Rasterization.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    Rasterization.polygonMode = Desc.bWire ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
    Rasterization.cullMode = VK_CULL_MODE_NONE;
    Rasterization.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    Rasterization.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo Multisample;
    Multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    Multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo DepthState;
    DepthState.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    DepthState.depthTestEnable = Desc.Depth != VK_FORMAT_UNDEFINED && Desc.bDepthTest;
    DepthState.depthWriteEnable = DepthState.depthTestEnable;
    DepthState.depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL;
    const bool bColor = Desc.Color != VK_FORMAT_UNDEFINED;
    const VkPipelineColorBlendAttachmentState Blend = GetBlend(Desc.Blend);
    VkPipelineColorBlendStateCreateInfo BlendState;
    BlendState.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    BlendState.attachmentCount = bColor ? 1u : 0u;
    BlendState.pAttachments = &Blend;
    const VkDynamicState DynamicStates[] = {
        VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_CULL_MODE, VK_DYNAMIC_STATE_FRONT_FACE};
    VkPipelineDynamicStateCreateInfo Dynamic;
    Dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    Dynamic.dynamicStateCount = Desc.Input == EVertexInput::Mesh ? 4u : 2u;
    Dynamic.pDynamicStates = DynamicStates;
    VkPipelineRenderingCreateInfo RenderingInfo;
    RenderingInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    RenderingInfo.colorAttachmentCount = bColor ? 1u : 0u;
    RenderingInfo.pColorAttachmentFormats = &Desc.Color;
    RenderingInfo.depthAttachmentFormat = Desc.Depth;
    VkGraphicsPipelineCreateInfo PipelineInfo;
    PipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    PipelineInfo.pNext = &RenderingInfo;
    PipelineInfo.stageCount = Desc.Fragment != nullptr ? 2u : 1u;
    PipelineInfo.pStages = Stages;
    PipelineInfo.pVertexInputState = &VertexInput;
    PipelineInfo.pInputAssemblyState = &Assembly;
    PipelineInfo.pViewportState = &ViewportState;
    PipelineInfo.pRasterizationState = &Rasterization;
    PipelineInfo.pMultisampleState = &Multisample;
    PipelineInfo.pDepthStencilState = &DepthState;
    PipelineInfo.pColorBlendState = &BlendState;
    PipelineInfo.pDynamicState = &Dynamic;
    PipelineInfo.layout = Layout;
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
    VkComputePipelineCreateInfo PipelineInfo;
    PipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    PipelineInfo.stage = GetStage(VK_SHADER_STAGE_COMPUTE_BIT, Module.GetValue(), Desc.Compute);
    PipelineInfo.layout = Layout;
    VkPipeline Created = VK_NULL_HANDLE;
    const VkResult Result =
        vkCreateComputePipelines(Device.GetDevice(), VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Created);
    vkDestroyShaderModule(Device.GetDevice(), Module.GetValue(), nullptr);
    return Finish(Device, Result, Created, Desc.Label);
}

VkPipelineVertexInputStateCreateInfo FVulkanPipelines::GetVertexInput(EVertexInput Input)
{
    // A mesh's vertex: the position from the stream of positions, then normal, texture point and tangent from the
    // stream beside it; depth reads the positions alone. A sprite's vertex is one stream
    static constexpr VkVertexInputBindingDescription MeshBindings[] = {
        VkVertexInputBindingDescription(0, sizeof(FVector), VK_VERTEX_INPUT_RATE_VERTEX),
        VkVertexInputBindingDescription(1, sizeof(FMeshAttributes), VK_VERTEX_INPUT_RATE_VERTEX),
    };
    static constexpr VkVertexInputAttributeDescription MeshAttributes[] = {
        VkVertexInputAttributeDescription(0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0),
        VkVertexInputAttributeDescription(1, 1, VK_FORMAT_R32G32B32_SFLOAT, offsetof(FMeshAttributes, Normal)),
        VkVertexInputAttributeDescription(2, 1, VK_FORMAT_R32G32_SFLOAT, offsetof(FMeshAttributes, TextureCoordinate)),
        VkVertexInputAttributeDescription(3, 1, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(FMeshAttributes, Tangent)),
    };
    static_assert(offsetof(FMeshAttributes, TangentSign) == offsetof(FMeshAttributes, Tangent) + sizeof(FVector),
        "The tangent and its sign are read as one float4");
    static constexpr VkVertexInputBindingDescription SpriteBindings[] = {
        VkVertexInputBindingDescription(0, sizeof(FDrawVertex), VK_VERTEX_INPUT_RATE_VERTEX)};
    static constexpr VkVertexInputAttributeDescription SpriteAttributes[] = {
        VkVertexInputAttributeDescription(0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(FDrawVertex, Position)),
        VkVertexInputAttributeDescription(1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(FDrawVertex, TextureCoordinate)),
        VkVertexInputAttributeDescription(2, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(FDrawVertex, Color)),
        VkVertexInputAttributeDescription(3, 0, VK_FORMAT_R32_UINT, offsetof(FDrawVertex, Texture)),
    };
    const bool bSprite = Input == EVertexInput::Sprite;
    const bool bMesh = Input == EVertexInput::Mesh;
    const uint32 Streams = bMesh ? 2u : (Input == EVertexInput::None ? 0u : 1u);
    VkPipelineVertexInputStateCreateInfo VertexInput = VkPipelineVertexInputStateCreateInfo();
    VertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    VertexInput.vertexBindingDescriptionCount = Streams;
    VertexInput.pVertexBindingDescriptions = bSprite ? SpriteBindings : MeshBindings;
    VertexInput.vertexAttributeDescriptionCount = bMesh || bSprite ? 4u : Streams;
    VertexInput.pVertexAttributeDescriptions = bSprite ? SpriteAttributes : MeshAttributes;
    return VertexInput;
}

VkPipelineShaderStageCreateInfo FVulkanPipelines::GetStage(
    VkShaderStageFlagBits Stage, VkShaderModule Module, const char* Entry)
{
    VkPipelineShaderStageCreateInfo StageInfo = VkPipelineShaderStageCreateInfo();
    StageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    StageInfo.stage = Stage;
    StageInfo.module = Module;
    StageInfo.pName = Entry;
    return StageInfo;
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
    VkPipelineColorBlendAttachmentState State = VkPipelineColorBlendAttachmentState();
    State.blendEnable = bBlend;
    State.srcColorBlendFactor = bBlend ? Source : VK_BLEND_FACTOR_ZERO;
    State.dstColorBlendFactor = bBlend ? Kept : VK_BLEND_FACTOR_ZERO;
    State.colorBlendOp = Blend == EBlend::Max ? VK_BLEND_OP_MAX : VK_BLEND_OP_ADD;
    State.srcAlphaBlendFactor = bBlend ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_ZERO;
    State.dstAlphaBlendFactor = bBlend ? KeptAlpha : VK_BLEND_FACTOR_ZERO;
    State.alphaBlendOp = State.colorBlendOp;
    State.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    return State;
}

void FVulkanPipelines::BeginRendering(VkCommandBuffer Commands, VkRect2D Area, VkImageView Color, VkImageView Depth,
    VkAttachmentLoadOp Load, const VkClearColorValue& Clear)
{
    VkClearValue ColorClear;
    ColorClear.color = Clear;
    VkClearValue DepthClear;
    DepthClear.depthStencil = VkClearDepthStencilValue(0.0f, 0);
    const VkRenderingAttachmentInfo ColorAttachment =
        GetAttachment(Color, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, Load, ColorClear);
    const VkRenderingAttachmentInfo DepthAttachment =
        GetAttachment(Depth, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, Load, DepthClear);
    VkRenderingInfo Rendering;
    Rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    Rendering.renderArea = Area;
    Rendering.layerCount = 1;
    Rendering.colorAttachmentCount = Color != VK_NULL_HANDLE ? 1u : 0u;
    Rendering.pColorAttachments = Color != VK_NULL_HANDLE ? &ColorAttachment : nullptr;
    Rendering.pDepthAttachment = Depth != VK_NULL_HANDLE ? &DepthAttachment : nullptr;
    vkCmdBeginRendering(Commands, &Rendering);
}

void FVulkanPipelines::SetFullViewport(VkCommandBuffer Commands, VkExtent2D Size)
{
    const VkViewport Viewport =
        VkViewport(0.0f, 0.0f, static_cast<float>(Size.width), static_cast<float>(Size.height), 0.0f, 1.0f);
    const VkRect2D Scissor = VkRect2D(VkOffset2D(0, 0), Size);
    vkCmdSetViewport(Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Commands, 0, 1, &Scissor);
}

TResult<VkShaderModule> FVulkanPipelines::CreateModule(
    const MVulkanDevice& Device, TArrayView<const uint32> Spirv, FStringView Label)
{
    VkShaderModuleCreateInfo ModuleInfo;
    ModuleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    ModuleInfo.codeSize = static_cast<size_t>(Spirv.Num()) * sizeof(uint32);
    ModuleInfo.pCode = Spirv.GetData();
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

VkRenderingAttachmentInfo FVulkanPipelines::GetAttachment(
    VkImageView View, VkImageLayout Layout, VkAttachmentLoadOp Load, const VkClearValue& Clear)
{
    VkRenderingAttachmentInfo Attachment = VkRenderingAttachmentInfo();
    Attachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    Attachment.imageView = View;
    Attachment.imageLayout = Layout;
    Attachment.loadOp = Load;
    Attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    Attachment.clearValue = Clear;
    return Attachment;
}
