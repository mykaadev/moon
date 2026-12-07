#include "Rendering/Vulkan/Library/FVulkanPipelines.h"

#include "Rendering/Vulkan/MVulkanDevice.h"

TResult<VkPipeline> FVulkanPipelines::CreateGraphics(
    const MVulkanDevice& Device, const FGraphicsPipelineDesc& Desc, FStringView Label)
{
    const TResult<VkShaderModule> Module = CreateModule(Device, Desc.Spirv, Label);
    if (Module.IsError())
    {
        return Module.GetError();
    }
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
    const VkPipelineVertexInputStateCreateInfo VertexInput{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = static_cast<uint32>(Desc.Bindings.Num()),
        .pVertexBindingDescriptions = Desc.Bindings.GetData(),
        .vertexAttributeDescriptionCount = static_cast<uint32>(Desc.Attributes.Num()),
        .pVertexAttributeDescriptions = Desc.Attributes.GetData(),
    };
    const VkPipelineInputAssemblyStateCreateInfo Assembly{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    const VkPipelineViewportStateCreateInfo ViewportState{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1};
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
        .depthTestEnable = Desc.bDepthTest,
        .depthWriteEnable = Desc.bDepthTest,
        .depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL,
    };
    const bool bColor = Desc.Color != VK_FORMAT_UNDEFINED;
    const VkPipelineColorBlendStateCreateInfo BlendState{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = bColor ? 1u : 0u,
        .pAttachments = &Desc.Blend};
    const VkDynamicState DynamicStates[] = {
        VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_CULL_MODE, VK_DYNAMIC_STATE_FRONT_FACE};
    const VkPipelineDynamicStateCreateInfo Dynamic{.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = Desc.bDynamicFaces ? 4u : 2u,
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
        .layout = Desc.Layout,
    };
    VkPipeline Created = VK_NULL_HANDLE;
    const VkResult Result =
        vkCreateGraphicsPipelines(Device.GetDevice(), VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Created);
    vkDestroyShaderModule(Device.GetDevice(), Module.GetValue(), nullptr);
    return Finish(Device, Result, Created, Label);
}

TResult<VkPipeline> FVulkanPipelines::CreateCompute(const MVulkanDevice& Device, TArrayView<const uint32> Spirv,
    const char* Entry, VkPipelineLayout Layout, FStringView Label)
{
    const TResult<VkShaderModule> Module = CreateModule(Device, Spirv, Label);
    if (Module.IsError())
    {
        return Module.GetError();
    }
    const VkComputePipelineCreateInfo PipelineInfo{
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT,
            .module = Module.GetValue(),
            .pName = Entry},
        .layout = Layout,
    };
    VkPipeline Created = VK_NULL_HANDLE;
    const VkResult Result =
        vkCreateComputePipelines(Device.GetDevice(), VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Created);
    vkDestroyShaderModule(Device.GetDevice(), Module.GetValue(), nullptr);
    return Finish(Device, Result, Created, Label);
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
