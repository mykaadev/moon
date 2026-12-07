#include "Rendering/Vulkan/MVulkanFrames.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/RenderingTypes.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanScene.h"

#include <cstddef>

TResult<void> MVulkanFrames::ReloadShader(FStringView Name, TArrayView<const uint32> Spirv)
{
    if (Name != "Sprite")
    {
        return Scene->ReloadShader(Name, Spirv);
    }
    return CreatePipelines(Spirv);
}

TResult<void> MVulkanFrames::CreatePipelines(TArrayView<const uint32> Spirv)
{
    TResult<VkPipeline> Drawn = CreatePipeline(Spirv, false);
    if (Drawn.IsError())
    {
        return Drawn.GetError();
    }
    TResult<VkPipeline> Layers = CreatePipeline(Spirv, true);
    if (Layers.IsError())
    {
        vkDestroyPipeline(Device.GetDevice(), Drawn.GetValue(), nullptr);
        return Layers.GetError();
    }
    vkDeviceWaitIdle(Device.GetDevice());
    vkDestroyPipeline(Device.GetDevice(), Pipeline, nullptr);
    vkDestroyPipeline(Device.GetDevice(), LayersPipeline, nullptr);
    Pipeline = Drawn.GetValue();
    LayersPipeline = Layers.GetValue();
    return {};
}

TResult<void> MVulkanFrames::CreatePipelineLayout()
{
    const VkDevice Handle = Device.GetDevice();
    const VkPushConstantRange Constants{
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT, .offset = 0, .size = sizeof(FSpriteConstants)};
    const VkDescriptorSetLayout TextureLayout = Device.GetTextureLayout();
    const VkPipelineLayoutCreateInfo LayoutInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &TextureLayout,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &Constants};
    if (vkCreatePipelineLayout(Handle, &LayoutInfo, nullptr, &PipelineLayout) != VK_SUCCESS)
    {
        return MakeError("Cannot create the sprite pipeline's layout.");
    }
    return {};
}

TResult<VkPipeline> MVulkanFrames::CreatePipeline(TArrayView<const uint32> Spirv, bool bLayers)
{
    const VkDevice Handle = Device.GetDevice();
    const VkShaderModuleCreateInfo ModuleInfo{.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = static_cast<size_t>(Spirv.Num()) * sizeof(uint32),
        .pCode = Spirv.GetData()};
    VkShaderModule Module = VK_NULL_HANDLE;
    if (vkCreateShaderModule(Handle, &ModuleInfo, nullptr, &Module) != VK_SUCCESS)
    {
        return MakeError("Cannot load the sprite shader.");
    }

    const VkPipelineShaderStageCreateInfo Stages[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_VERTEX_BIT,
            .module = Module,
            .pName = "VertexMain"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
            .module = Module,
            .pName = bLayers ? "FragmentLayers" : "FragmentMain"},
    };
    const VkVertexInputBindingDescription Binding{
        .binding = 0, .stride = sizeof(FDrawVertex), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription Attributes[] = {
        {.location = 0, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(FDrawVertex, Position)},
        {.location = 1,
            .binding = 0,
            .format = VK_FORMAT_R32G32_SFLOAT,
            .offset = offsetof(FDrawVertex, TextureCoordinate)},
        {.location = 2, .binding = 0, .format = VK_FORMAT_R8G8B8A8_UNORM, .offset = offsetof(FDrawVertex, Color)},
        {.location = 3, .binding = 0, .format = VK_FORMAT_R32_UINT, .offset = offsetof(FDrawVertex, Texture)},
    };
    const VkPipelineVertexInputStateCreateInfo VertexInput{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = 1,
        .pVertexBindingDescriptions = &Binding,
        .vertexAttributeDescriptionCount = 4,
        .pVertexAttributeDescriptions = Attributes,
    };
    const VkPipelineInputAssemblyStateCreateInfo Assembly{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    const VkPipelineViewportStateCreateInfo Viewport{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1};
    const VkPipelineRasterizationStateCreateInfo Rasterization{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_NONE,
        .lineWidth = 1.0f};
    const VkPipelineMultisampleStateCreateInfo Multisample{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};

    // Over what is there, by the source's alpha; or added to it, by the source's alpha
    const VkPipelineColorBlendAttachmentState Blend{
        .blendEnable = VK_TRUE,
        .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
        .dstColorBlendFactor = bLayers ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorBlendOp = VK_BLEND_OP_ADD,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask =
            VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };
    const VkPipelineColorBlendStateCreateInfo BlendState{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = 1,
        .pAttachments = &Blend};
    const VkDynamicState DynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    const VkPipelineDynamicStateCreateInfo Dynamic{.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = 2,
        .pDynamicStates = DynamicStates};
    const VkPipelineRenderingCreateInfo RenderingInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &ColorFormat};
    const VkGraphicsPipelineCreateInfo PipelineInfo{
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &RenderingInfo,
        .stageCount = 2,
        .pStages = Stages,
        .pVertexInputState = &VertexInput,
        .pInputAssemblyState = &Assembly,
        .pViewportState = &Viewport,
        .pRasterizationState = &Rasterization,
        .pMultisampleState = &Multisample,
        .pColorBlendState = &BlendState,
        .pDynamicState = &Dynamic,
        .layout = PipelineLayout,
    };
    VkPipeline Created = VK_NULL_HANDLE;
    const VkResult Result = vkCreateGraphicsPipelines(Handle, VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Created);
    vkDestroyShaderModule(Handle, Module, nullptr);
    if (Result != VK_SUCCESS)
    {
        return MakeError("Cannot create the sprite pipeline: Vulkan error {}.", static_cast<int32>(Result));
    }
    Device.SetName(VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<uint64>(Created), bLayers ? "Sprites' layers" : "Sprites");
    return Created;
}

void MVulkanFrames::RecordPasses(VkCommandBuffer Commands, FFrameSlot& Slot, const FDrawList& List)
{
    // How many scenes each target has had this frame, by its serial: a view is named by its target and its order there
    TMap<uint64, int32> ScenesOfTarget;
    for (const FDrawPass& Pass : List.Passes)
    {
        if (Pass.Batches.IsEmpty() && !Pass.Clear.IsSet() && !Pass.Scene.IsSet())
        {
            continue;
        }
        // The frame's own image is named 0
        FVulkanImage& Target = Pass.Target != nullptr ? *Pass.Target : *FrameImage;
        const uint64 TargetSerial = Pass.Target != nullptr ? Pass.Target->Serial : 0;
        uint64 ViewKey = 0;
        if (Pass.Scene.IsSet())
        {
            int32& Index = ScenesOfTarget.FindOrAdd(TargetSerial);
            ViewKey = (TargetSerial << 8) | static_cast<uint64>(FMath::Min(Index, 255));
            ++Index;
            Scene->Record(Commands, *this, Pass.Scene.GetValue(), ViewKey, TargetSerial, FrameNumber);
        }
        RecordPass(Commands, Slot, Pass, Target, ViewKey);

        // A drawn target is ready to be read, by later passes or the UI
        if (Pass.Target != nullptr)
        {
            const FGpuAccess Read[] = {{.Image = &Target, .Use = EGpuUse::ShaderRead}};
            FVulkanBarriers::Use(Commands, FrameNumber, Read);
        }
    }
}

void MVulkanFrames::RecordPass(
    VkCommandBuffer Commands, FFrameSlot& Slot, const FDrawPass& Pass, FVulkanImage& Target, uint64 ViewKey)
{
    const FGpuAccess Drawn[] = {{.Image = &Target, .Use = EGpuUse::ColorTarget}};
    FVulkanBarriers::Use(Commands, FrameNumber, Drawn);
    const FColor Clear = Pass.Clear.IsSet() ? Pass.Clear.GetValue() : FColor::Black();
    const VkRenderingAttachmentInfo Attachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Target.View,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = Pass.Clear.IsSet() ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.color = {.float32 = {Clear.R / 255.0f, Clear.G / 255.0f, Clear.B / 255.0f, Clear.A / 255.0f}}},
    };
    const VkRenderingInfo Rendering{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, Target.Extent},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &Attachment,
    };
    Device.BeginLabel(Commands, Pass.Target != nullptr ? "Render target" : "Frame");
    vkCmdBeginRendering(Commands, &Rendering);
    if (Pass.Scene.IsSet())
    {
        BeginZone(Commands, "GPU.Tonemap");
        Scene->Composite(Commands, *this, Pass.Scene.GetValue(), ViewKey);
        EndZone(Commands);
    }
    RecordBatches(Commands, Slot, Pass, Target);

    // The scene's shapes on top come last, over the 2D drawing too
    if (Pass.Scene.IsSet())
    {
        Scene->DrawForeground(Commands, *this, Pass.Scene.GetValue(), ViewKey);
    }
    vkCmdEndRendering(Commands);
    Device.EndLabel(Commands);
}

void MVulkanFrames::RecordBatches(
    VkCommandBuffer Commands, FFrameSlot& Slot, const FDrawPass& Pass, const FVulkanImage& Target)
{
    const VkDescriptorSet TextureSet = Device.GetTextureSet();
    const VkDeviceSize Offset = 0;
    VkPipeline Bound = Pipeline;
    vkCmdBindPipeline(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, Bound);
    vkCmdBindDescriptorSets(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, PipelineLayout, 0, 1, &TextureSet, 0, nullptr);
    vkCmdBindVertexBuffers(Commands, 0, 1, &Slot.Vertices->Buffer, &Offset);
    vkCmdBindIndexBuffer(Commands, Slot.Indices->Buffer, 0, VK_INDEX_TYPE_UINT32);
    const int32 TargetWidth = static_cast<int32>(Target.Extent.width);
    const int32 TargetHeight = static_cast<int32>(Target.Extent.height);
    for (const FDrawBatch& Batch : Pass.Batches)
    {
        if (const VkPipeline Wanted = Batch.bLayers ? LayersPipeline : Pipeline; Wanted != Bound)
        {
            Bound = Wanted;
            vkCmdBindPipeline(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, Bound);
        }
        const FVector2 Size{FMath::Max(Batch.ViewportSize.X, 1.0f), FMath::Max(Batch.ViewportSize.Y, 1.0f)};
        const VkViewport Viewport{Batch.ViewportPosition.X, Batch.ViewportPosition.Y, Size.X, Size.Y, 0.0f, 1.0f};
        vkCmdSetViewport(Commands, 0, 1, &Viewport);

        // Drawing stays inside the viewport and the target
        const int32 Left = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.X), 0, TargetWidth);
        const int32 Top = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.Y), 0, TargetHeight);
        const int32 Right = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.X + Size.X), Left, TargetWidth);
        const int32 Bottom = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.Y + Size.Y), Top, TargetHeight);
        const VkRect2D Scissor{{Left, Top}, {static_cast<uint32>(Right - Left), static_cast<uint32>(Bottom - Top)}};
        vkCmdSetScissor(Commands, 0, 1, &Scissor);

        const FSpriteConstants Constants{.Scale = {2.0f / Size.X, 2.0f / Size.Y}, .Offset = {-1.0f, -1.0f}};
        vkCmdPushConstants(Commands, PipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Constants), &Constants);
        vkCmdDrawIndexed(Commands, Batch.IndexCount, 1, Batch.FirstIndex, 0, 0);
        CountDraws(1);
    }
}
