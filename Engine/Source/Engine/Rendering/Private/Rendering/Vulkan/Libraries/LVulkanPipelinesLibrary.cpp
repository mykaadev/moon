#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

#include <cstddef>

TResult<VkPipeline> LVulkanPipelinesLibrary::Create(
    const MVulkanDevice& Device, const FPipelineDesc& Desc, TArrayView<const uint32> Spirv, VkPipelineLayout Layout)
{
    if (Desc.Compute != nullptr)
    {
        return CreateCompute(Device, Desc, Spirv, Layout);
    }
    return CreateGraphics(Device, Desc, Spirv, Layout);
}

TResult<VkPipeline> LVulkanPipelinesLibrary::CreateGraphics(
    const MVulkanDevice& Device, const FPipelineDesc& Desc, TArrayView<const uint32> Spirv, VkPipelineLayout Layout)
{
    const TResult<VkShaderModule> Module = CreateModule(Device, Spirv, Desc.Label);
    ENGINE_RETURN_IF_ERROR(Module);
    const bool bOther = !Desc.VertexSpirv.IsEmpty();
    const TResult<VkShaderModule> Other = bOther ? CreateModule(Device, Desc.VertexSpirv, Desc.Label) : TResult<VkShaderModule>(Module.GetValue());
    if (Other.IsError())
    {
        vkDestroyShaderModule(Device.GetDevice(), Module.GetValue(), nullptr);
        return Other.GetError();
    }
    const FShaderConstants Constants(Desc);
    const VkPipelineShaderStageCreateInfo Stages[] = {
        GetStage(VK_SHADER_STAGE_VERTEX_BIT, Other.GetValue(), Desc.Vertex, Constants.Info),
        GetStage(VK_SHADER_STAGE_FRAGMENT_BIT, Module.GetValue(), Desc.Fragment, Constants.Info),
    };
    const VkPipelineVertexInputStateCreateInfo VertexInput = GetVertexInput(Desc.Input);
    VkPipelineInputAssemblyStateCreateInfo Assembly;
    Assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    Assembly.topology = Desc.bStrip ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo ViewportState;
    ViewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    ViewportState.viewportCount = 1;
    ViewportState.scissorCount = 1;

    // Both sides drawn, as the mesh shader turns a back face's normal around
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
    DepthState.depthWriteEnable = DepthState.depthTestEnable && Desc.bWritesDepth;
    DepthState.depthCompareOp = Desc.bReplaceDepth ? VK_COMPARE_OP_ALWAYS : VK_COMPARE_OP_GREATER_OR_EQUAL;
    const bool bColor = Desc.Color != VK_FORMAT_UNDEFINED;
    const uint32 ColorCount = !bColor ? 0u : (Desc.Second != VK_FORMAT_UNDEFINED ? 2u : 1u);
    const VkPipelineColorBlendAttachmentState Blends[] = {GetBlend(Desc.Blend), GetBlend(EBlend::None)};
    const VkFormat ColorFormats[] = {Desc.Color, Desc.Second};
    VkPipelineColorBlendStateCreateInfo BlendState;
    BlendState.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    BlendState.attachmentCount = ColorCount;
    BlendState.pAttachments = Blends;
    const VkDynamicState DynamicStates[] = {
        VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_CULL_MODE, VK_DYNAMIC_STATE_FRONT_FACE};
    VkPipelineDynamicStateCreateInfo Dynamic;
    Dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    Dynamic.dynamicStateCount = Desc.bSetsFaces || Desc.Input == EVertexInput::Mesh ? 4u : 2u;
    Dynamic.pDynamicStates = DynamicStates;
    VkPipelineRenderingCreateInfo RenderingInfo;
    RenderingInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    RenderingInfo.colorAttachmentCount = ColorCount;
    RenderingInfo.pColorAttachmentFormats = ColorFormats;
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
        vkCreateGraphicsPipelines(Device.GetDevice(), Device.GetPipelineCache(), 1, &PipelineInfo, nullptr, &Created);
    vkDestroyShaderModule(Device.GetDevice(), Module.GetValue(), nullptr);
    if (bOther)
    {
        vkDestroyShaderModule(Device.GetDevice(), Other.GetValue(), nullptr);
    }
    return Finish(Device, Result, Created, Desc.Label);
}

TResult<VkPipeline> LVulkanPipelinesLibrary::CreateCompute(
    const MVulkanDevice& Device, const FPipelineDesc& Desc, TArrayView<const uint32> Spirv, VkPipelineLayout Layout)
{
    const TResult<VkShaderModule> Module = CreateModule(Device, Spirv, Desc.Label);
    ENGINE_RETURN_IF_ERROR(Module);
    VkComputePipelineCreateInfo PipelineInfo;
    PipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    const FShaderConstants Constants(Desc);
    PipelineInfo.stage = GetStage(VK_SHADER_STAGE_COMPUTE_BIT, Module.GetValue(), Desc.Compute, Constants.Info);
    PipelineInfo.layout = Layout;
    VkPipeline Created = VK_NULL_HANDLE;
    const VkResult Result =
        vkCreateComputePipelines(Device.GetDevice(), Device.GetPipelineCache(), 1, &PipelineInfo, nullptr, &Created);
    vkDestroyShaderModule(Device.GetDevice(), Module.GetValue(), nullptr);
    return Finish(Device, Result, Created, Desc.Label);
}

VkPipelineVertexInputStateCreateInfo LVulkanPipelinesLibrary::GetVertexInput(EVertexInput Input)
{
    // A mesh's vertex: positions in one stream, the rest in another; depth reads positions only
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
        VkVertexInputAttributeDescription(3, 0, VK_FORMAT_R16G16_UINT, offsetof(FDrawVertex, Texture)),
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

VkPipelineShaderStageCreateInfo LVulkanPipelinesLibrary::GetStage(
    VkShaderStageFlagBits Stage, VkShaderModule Module, const char* Entry, const VkSpecializationInfo& Constants)
{
    VkPipelineShaderStageCreateInfo StageInfo = VkPipelineShaderStageCreateInfo();
    StageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    StageInfo.stage = Stage;
    StageInfo.module = Module;
    StageInfo.pName = Entry;
    StageInfo.pSpecializationInfo = &Constants;
    return StageInfo;
}

VkPipelineColorBlendAttachmentState LVulkanPipelinesLibrary::GetBlend(EBlend Blend)
{
    // How the color and what is already there are weighted for each blend mode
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

void LVulkanPipelinesLibrary::BeginRendering(VkCommandBuffer Commands, VkRect2D Area, VkImageView Color, VkImageView Depth,
    VkAttachmentLoadOp Load, const VkClearColorValue& Clear, VkImageView Second)
{
    VkClearValue ColorClear;
    ColorClear.color = Clear;
    VkClearValue DepthClear;
    DepthClear.depthStencil = VkClearDepthStencilValue(0.0f, 0);
    const VkRenderingAttachmentInfo ColorAttachments[] = {
        GetAttachment(Color, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, Load, ColorClear),
        GetAttachment(Second, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, Load, ColorClear),
    };
    const VkRenderingAttachmentInfo DepthAttachment =
        GetAttachment(Depth, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, Load, DepthClear);
    VkRenderingInfo Rendering;
    Rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    Rendering.renderArea = Area;
    Rendering.layerCount = 1;
    Rendering.colorAttachmentCount = Color == VK_NULL_HANDLE ? 0u : (Second != VK_NULL_HANDLE ? 2u : 1u);
    Rendering.pColorAttachments = Color != VK_NULL_HANDLE ? ColorAttachments : nullptr;
    Rendering.pDepthAttachment = Depth != VK_NULL_HANDLE ? &DepthAttachment : nullptr;
    vkCmdBeginRendering(Commands, &Rendering);
}

void LVulkanPipelinesLibrary::SetFullViewport(VkCommandBuffer Commands, VkExtent2D Size)
{
    const VkViewport Viewport =
        VkViewport(0.0f, 0.0f, static_cast<float>(Size.width), static_cast<float>(Size.height), 0.0f, 1.0f);
    const VkRect2D Scissor = VkRect2D(VkOffset2D(0, 0), Size);
    vkCmdSetViewport(Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Commands, 0, 1, &Scissor);
}

TResult<VkShaderModule> LVulkanPipelinesLibrary::CreateModule(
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

TResult<VkPipeline> LVulkanPipelinesLibrary::Finish(
    const MVulkanDevice& Device, VkResult Result, VkPipeline Created, FStringView Label)
{
    if (Result != VK_SUCCESS)
    {
        return MakeError("Cannot create the pipeline '{}': Vulkan error {}.", Label, static_cast<int32>(Result));
    }
    Device.SetName(VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<uint64>(Created), Label);
    return Created;
}

VkRenderingAttachmentInfo LVulkanPipelinesLibrary::GetAttachment(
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
