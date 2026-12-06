#include "Rendering/Vulkan/MVulkanFrames.h"

#include "Rendering/Data/FDrawList.h"
#include "Images/Data/FImage.h"
#include "Rendering/RenderingTypes.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanScene.h"
#include "Rendering/Vulkan/MVulkanSwapchain.h"

#include "Profiling/Library/FTrace.h"

#include "Shaders/Sprite.spv.h"

#include <imgui.h>
#include <imgui_impl_vulkan.h>

#include <cstddef>
#include <cstring>

static constexpr FLogCategory LogVulkanFrames{"Vulkan"};

// The most textures the UI shows at once, such as asset thumbnails
static constexpr uint32 MaxUITextures = 2048;

TResult<TUniquePtr<MVulkanFrames>> MVulkanFrames::Create(MVulkanDevice& InDevice, MVulkanSwapchain* InSwapchain)
{
    TUniquePtr<MVulkanFrames> Frames(new MVulkanFrames(InDevice, InSwapchain));
    if (const TResult<void> Result = Frames->CreateObjects(); Result.IsError())
    {
        return Result.GetError();
    }
    return Frames;
}

MVulkanFrames::MVulkanFrames(MVulkanDevice& InDevice, MVulkanSwapchain* InSwapchain)
    : Device(InDevice), Swapchain(InSwapchain)
{
}

MVulkanFrames::~MVulkanFrames()
{
    const VkDevice Handle = Device.GetDevice();
    vkDeviceWaitIdle(Handle);
    StopUI();
    Scene.Reset();
    vkDestroyPipeline(Handle, Pipeline, nullptr);
    vkDestroyPipeline(Handle, LayersPipeline, nullptr);
    vkDestroyPipelineLayout(Handle, PipelineLayout, nullptr);
    for (FFrameSlot& Slot : Slots)
    {
        vkDestroyCommandPool(Handle, Slot.Pool, nullptr);
        vkDestroyFence(Handle, Slot.Done, nullptr);
        vkDestroySemaphore(Handle, Slot.ImageReady, nullptr);
        vkDestroyQueryPool(Handle, Slot.Queries, nullptr);
        Device.ReleaseLater(Slot.Vertices, Slot.VertexMemory);
        Device.ReleaseLater(Slot.Indices, Slot.IndexMemory);
    }
    Device.ReleaseLater(ReadBackBuffer, ReadBackMemory);
    Device.ReleaseLater(MoveTemp(FrameImage));
}

void MVulkanFrames::BeginFrame(VkExtent2D Size)
{
    ++FrameNumber;
    Current = static_cast<int32>(FrameNumber % 2);
    FFrameSlot& Slot = Slots[Current];
    {
        ENGINE_TRACE_SCOPE("Render.WaitForGpu");
        vkWaitForFences(Device.GetDevice(), 1, &Slot.Done, VK_TRUE, UINT64_MAX);
    }
    if (Slot.bTimed)
    {
        TraceTimes(Slot);
        Slot.bTimed = false;
    }

    // The frame this slot held is done, and every frame before it
    Scene->ReadFinished(Current);
    Device.CollectGarbage(Slot.FrameNumber);
    Device.BeginFrame(FrameNumber);
    Scene->ReleaseUnused(FrameNumber);
    Slot.FrameNumber = FrameNumber;
    AcquiredImage.Reset();

    Size.width = FMath::Max(Size.width, 1u);
    Size.height = FMath::Max(Size.height, 1u);
    if (!FrameImage.IsValid() || FrameImage->Extent.width != Size.width || FrameImage->Extent.height != Size.height)
    {
        Device.ReleaseLater(MoveTemp(FrameImage));
        TResult<TUniquePtr<FVulkanImage>> Created = Device.CreateImage(Size.width, Size.height, ColorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, "Frame");
        ENGINE_CHECKF(!Created.IsError(), "{}", Created.GetError().Message);
        FrameImage = Created.StealValue();
    }
}

TOptional<VkExtent2D> MVulkanFrames::GetFrameSize() const
{
    if (!FrameImage.IsValid())
    {
        return {};
    }
    return FrameImage->Extent;
}

void MVulkanFrames::Submit(const FDrawList& List, ImDrawData* UI, bool bReadBack)
{
    FFrameSlot& Slot = Slots[Current];
    const VkDevice Handle = Device.GetDevice();
    vkResetFences(Handle, 1, &Slot.Done);

    // The frame's vertices and indices, where the GPU reads them
    const VkDeviceSize VertexBytes = static_cast<VkDeviceSize>(FMath::Max(List.Vertices.Num(), 1)) * sizeof(FDrawVertex);
    const VkDeviceSize IndexBytes = static_cast<VkDeviceSize>(FMath::Max(List.Indices.Num(), 1)) * sizeof(uint32);
    static constexpr VmaAllocationCreateFlags Written = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    Reserve(Slot.Vertices, Slot.VertexMemory, Slot.VertexData, Slot.VertexCapacity, VertexBytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, Written);
    Reserve(Slot.Indices, Slot.IndexMemory, Slot.IndexData, Slot.IndexCapacity, IndexBytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, Written);
    if (!List.Vertices.IsEmpty())
    {
        std::memcpy(Slot.VertexData, List.Vertices.GetData(), static_cast<size_t>(List.Vertices.Num()) * sizeof(FDrawVertex));
        std::memcpy(Slot.IndexData, List.Indices.GetData(), static_cast<size_t>(List.Indices.Num()) * sizeof(uint32));
        vmaFlushAllocation(Device.GetAllocator(), Slot.VertexMemory, 0, VK_WHOLE_SIZE);
        vmaFlushAllocation(Device.GetAllocator(), Slot.IndexMemory, 0, VK_WHOLE_SIZE);
    }

    vkResetCommandPool(Handle, Slot.Pool, 0);
    const VkCommandBuffer Commands = Slot.Commands;
    const VkCommandBufferBeginInfo BeginInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    vkBeginCommandBuffer(Commands, &BeginInfo);
    Slot.Zones.Clear();
    Slot.OpenZones.Clear();
    Slot.NextQuery = 0;
    GpuDraws = 0;
    CascadesDrawn = 0;
    MaskedShadowDraws = 0;
    ShadowRegionsDrawn = 0;
    ShadowMovingCasters = 0;
    if (Device.CanTimestamp())
    {
        vkCmdResetQueryPool(Commands, Slot.Queries, 0, MaxQueries);
    }
    BeginZone(Commands, "GPU.Frame");
    {
        ENGINE_TRACE_SCOPE("Render.Record");
        BeginZone(Commands, "GPU.Draw");
        RecordPasses(Commands, Slot, List);
        EndZone(Commands);

        // The UI over the frame
        BeginZone(Commands, "GPU.UI");
        if (UI != nullptr && bUIStarted)
        {
            const FGpuAccess Drawn[] = {{.Image = FrameImage.Get(), .Use = EGpuUse::ColorTarget}};
            FVulkanBarriers::Use(Commands, FrameNumber, Drawn);
            const VkRenderingAttachmentInfo Attachment{
                .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                .imageView = FrameImage->View,
                .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
                .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            };
            const VkRenderingInfo Rendering{.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, FrameImage->Extent}, .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &Attachment};
            vkCmdBeginRendering(Commands, &Rendering);
            ImGui_ImplVulkan_RenderDrawData(UI, Commands);
            vkCmdEndRendering(Commands);
        }
        EndZone(Commands);
    }

    // The frame into the window's next image
    BeginZone(Commands, "GPU.Copy");
    uint32 WindowImage = 0;
    bool bAcquired = false;
    if (Swapchain != nullptr)
    {
        ENGINE_TRACE_SCOPE("Render.Acquire");
        bAcquired = Swapchain->Acquire(FrameImage->Extent, Slot.ImageReady, WindowImage);
    }
    if (bAcquired)
    {
        AcquiredImage = WindowImage;
        const VkImage Target = Swapchain->GetImage(WindowImage);
        const VkExtent2D TargetSize = Swapchain->GetExtent();
        const FGpuAccess Copied[] = {{.Image = FrameImage.Get(), .Use = EGpuUse::TransferRead}};
        FVulkanBarriers::Use(Commands, FrameNumber, Copied);
        MVulkanDevice::TransitionImage(Commands, Target, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        const VkImageBlit Region{
            .srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
            .srcOffsets = {{0, 0, 0}, {static_cast<int32>(FrameImage->Extent.width), static_cast<int32>(FrameImage->Extent.height), 1}},
            .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
            .dstOffsets = {{0, 0, 0}, {static_cast<int32>(TargetSize.width), static_cast<int32>(TargetSize.height), 1}},
        };
        vkCmdBlitImage(Commands, FrameImage->Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, Target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &Region, VK_FILTER_LINEAR);
        MVulkanDevice::TransitionImage(Commands, Target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    }
    if (bReadBack)
    {
        const VkDeviceSize Bytes = static_cast<VkDeviceSize>(FrameImage->Extent.width) * FrameImage->Extent.height * 4;
        Reserve(ReadBackBuffer, ReadBackMemory, ReadBackData, ReadBackCapacity, Bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT);
        const FGpuAccess Copied[] = {{.Image = FrameImage.Get(), .Use = EGpuUse::TransferRead}};
        FVulkanBarriers::Use(Commands, FrameNumber, Copied);
        const VkBufferImageCopy Region{
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
            .imageExtent = {FrameImage->Extent.width, FrameImage->Extent.height, 1},
        };
        vkCmdCopyImageToBuffer(Commands, FrameImage->Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, ReadBackBuffer, 1, &Region);
    }
    EndZone(Commands);
    EndZone(Commands);
    vkEndCommandBuffer(Commands);

    const VkCommandBufferSubmitInfo CommandInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, .commandBuffer = Commands};
    const VkSemaphoreSubmitInfo WaitInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = Slot.ImageReady, .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
    const VkSemaphoreSubmitInfo SignalInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = AcquiredImage.IsSet() ? Swapchain->GetDoneSemaphore(WindowImage) : VK_NULL_HANDLE, .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
    const VkSubmitInfo2 SubmitInfo{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = AcquiredImage.IsSet() ? 1u : 0u,
        .pWaitSemaphoreInfos = &WaitInfo,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &CommandInfo,
        .signalSemaphoreInfoCount = AcquiredImage.IsSet() ? 1u : 0u,
        .pSignalSemaphoreInfos = &SignalInfo,
    };
    VkResult Result = VK_SUCCESS;
    {
        ENGINE_TRACE_SCOPE("Render.Submit");
        Result = vkQueueSubmit2(Device.GetQueue(), 1, &SubmitInfo, Slot.Done);
    }
    ENGINE_CHECKF(Result == VK_SUCCESS, "Cannot submit the frame: Vulkan error {}.", static_cast<int32>(Result));
    Slot.bTimed = Device.CanTimestamp();
    Slot.TraceFrame = FTrace::GetFrameIndex();
    Slot.SubmitNanoseconds = FTrace::Now();
    ENGINE_TRACE_COUNTER("Render.GpuDraws", GpuDraws);
    ENGINE_TRACE_COUNTER("Render.CascadesDrawn", CascadesDrawn);
    ENGINE_TRACE_COUNTER("Render.MaskedShadowDraws", MaskedShadowDraws);
    ENGINE_TRACE_COUNTER("Render.ShadowRegionsDrawn", ShadowRegionsDrawn);
    ENGINE_TRACE_COUNTER("Render.ShadowMovingCasters", ShadowMovingCasters);
}

void MVulkanFrames::BeginZone(VkCommandBuffer Commands, const char* Name)
{
    FFrameSlot& Slot = Slots[Current];
    Device.BeginLabel(Commands, Name);

    // Past the query pool's size, a region is only labeled
    const bool bTimed = Device.CanTimestamp() && Slot.NextQuery + 2 <= MaxQueries;
    if (Device.CanTimestamp() && !bTimed && !bQueriesFull)
    {
        bQueriesFull = true;
        FLog::Warning(LogVulkanFrames, "A frame has more than {} timed GPU regions; the GPU track leaves out the rest.", MaxQueries / 2);
    }
    if (bTimed)
    {
        vkCmdWriteTimestamp2(Commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, Slot.Queries, Slot.NextQuery);
        Slot.Zones.Add({.Name = Name, .StartQuery = Slot.NextQuery, .EndQuery = Slot.NextQuery + 1, .Depth = Slot.OpenZones.Num()});
        Slot.NextQuery += 2;
    }
    Slot.OpenZones.Add(bTimed ? Slot.Zones.Num() - 1 : -1);
}

void MVulkanFrames::EndZone(VkCommandBuffer Commands)
{
    FFrameSlot& Slot = Slots[Current];
    ENGINE_CHECKF(!Slot.OpenZones.IsEmpty(), "EndZone has no BeginZone to end.");
    const int32 Zone = Slot.OpenZones.Last();
    Slot.OpenZones.RemoveAt(Slot.OpenZones.Num() - 1);
    if (Zone >= 0)
    {
        vkCmdWriteTimestamp2(Commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, Slot.Queries, Slot.Zones[Zone].EndQuery);
    }
    Device.EndLabel(Commands);
}

TOptional<FLightProbe> MVulkanFrames::GetLightProbe(const FVulkanImage* Target) const
{
    return Scene->GetLightProbe(Target != nullptr ? Target->Serial : 0);
}

TResult<FImage> MVulkanFrames::ReadBack()
{
    if (ReadBackBuffer == VK_NULL_HANDLE)
    {
        return MakeError("No frame was read back.");
    }
    vkWaitForFences(Device.GetDevice(), 1, &Slots[Current].Done, VK_TRUE, UINT64_MAX);
    vmaInvalidateAllocation(Device.GetAllocator(), ReadBackMemory, 0, VK_WHOLE_SIZE);
    FImage Image;
    Image.Width = static_cast<int32>(FrameImage->Extent.width);
    Image.Height = static_cast<int32>(FrameImage->Extent.height);
    Image.Pixels.SetNum(Image.Width * Image.Height * 4);
    std::memcpy(Image.Pixels.GetData(), ReadBackData, static_cast<size_t>(Image.Pixels.Num()));

    // The window is opaque, whatever alpha the drawing left
    for (int32 Index = 3; Index < Image.Pixels.Num(); Index += 4)
    {
        Image.Pixels[Index] = 255;
    }
    return Image;
}

void MVulkanFrames::Present()
{
    if (AcquiredImage.IsSet())
    {
        ENGINE_TRACE_SCOPE("Render.QueuePresent");
        Swapchain->Present(AcquiredImage.GetValue());
        AcquiredImage.Reset();
    }
}

TResult<void> MVulkanFrames::StartUI()
{
    ImGui_ImplVulkan_InitInfo Info{};
    Info.ApiVersion = VK_API_VERSION_1_3;
    Info.Instance = Device.GetInstance();
    Info.PhysicalDevice = Device.GetPhysicalDevice();
    Info.Device = Device.GetDevice();
    Info.QueueFamily = Device.GetQueueFamily();
    Info.Queue = Device.GetQueue();
    Info.DescriptorPoolSize = IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE + MaxUITextures;
    Info.MinImageCount = 2;
    Info.ImageCount = 2;
    Info.UseDynamicRendering = true;
    Info.PipelineInfoMain.PipelineRenderingCreateInfo = VkPipelineRenderingCreateInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .colorAttachmentCount = 1, .pColorAttachmentFormats = &ColorFormat};
    if (!ImGui_ImplVulkan_Init(&Info))
    {
        return MakeError("Cannot start the UI's Vulkan drawing.");
    }
    bUIStarted = true;
    return {};
}

void MVulkanFrames::StopUI()
{
    if (bUIStarted)
    {
        vkDeviceWaitIdle(Device.GetDevice());
        ImGui_ImplVulkan_Shutdown();
        bUIStarted = false;
    }
}

TResult<void> MVulkanFrames::CreateObjects()
{
    const VkDevice Handle = Device.GetDevice();
    for (FFrameSlot& Slot : Slots)
    {
        const VkCommandPoolCreateInfo PoolInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, .queueFamilyIndex = Device.GetQueueFamily()};
        const VkFenceCreateInfo FenceInfo{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, .flags = VK_FENCE_CREATE_SIGNALED_BIT};
        const VkSemaphoreCreateInfo SemaphoreInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        const VkQueryPoolCreateInfo QueryInfo{.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = MaxQueries};
        if (vkCreateCommandPool(Handle, &PoolInfo, nullptr, &Slot.Pool) != VK_SUCCESS || vkCreateFence(Handle, &FenceInfo, nullptr, &Slot.Done) != VK_SUCCESS || vkCreateSemaphore(Handle, &SemaphoreInfo, nullptr, &Slot.ImageReady) != VK_SUCCESS || vkCreateQueryPool(Handle, &QueryInfo, nullptr, &Slot.Queries) != VK_SUCCESS)
        {
            return MakeError("Cannot create the objects of a frame.");
        }
        const VkCommandBufferAllocateInfo AllocateInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = Slot.Pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
        if (vkAllocateCommandBuffers(Handle, &AllocateInfo, &Slot.Commands) != VK_SUCCESS)
        {
            return MakeError("Cannot allocate a frame's command buffer.");
        }
    }
    if (const TResult<void> Layout = CreatePipelineLayout(); Layout.IsError())
    {
        return Layout;
    }
    if (const TResult<void> Created = CreatePipelines(SpriteSpirv); Created.IsError())
    {
        return Created;
    }
    TResult<TUniquePtr<MVulkanScene>> CreatedScene = MVulkanScene::Create(Device);
    if (CreatedScene.IsError())
    {
        return CreatedScene.GetError();
    }
    Scene = CreatedScene.StealValue();
    return {};
}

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
    const VkPushConstantRange Constants{.stageFlags = VK_SHADER_STAGE_VERTEX_BIT, .offset = 0, .size = sizeof(FSpriteConstants)};
    const VkDescriptorSetLayout TextureLayout = Device.GetTextureLayout();
    const VkPipelineLayoutCreateInfo LayoutInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &TextureLayout, .pushConstantRangeCount = 1, .pPushConstantRanges = &Constants};
    if (vkCreatePipelineLayout(Handle, &LayoutInfo, nullptr, &PipelineLayout) != VK_SUCCESS)
    {
        return MakeError("Cannot create the sprite pipeline's layout.");
    }
    return {};
}

TResult<VkPipeline> MVulkanFrames::CreatePipeline(TArrayView<const uint32> Spirv, bool bLayers)
{
    const VkDevice Handle = Device.GetDevice();
    const VkShaderModuleCreateInfo ModuleInfo{.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = static_cast<size_t>(Spirv.Num()) * sizeof(uint32), .pCode = Spirv.GetData()};
    VkShaderModule Module = VK_NULL_HANDLE;
    if (vkCreateShaderModule(Handle, &ModuleInfo, nullptr, &Module) != VK_SUCCESS)
    {
        return MakeError("Cannot load the sprite shader.");
    }

    const VkPipelineShaderStageCreateInfo Stages[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = Module, .pName = "VertexMain"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = Module, .pName = bLayers ? "FragmentLayers" : "FragmentMain"},
    };
    const VkVertexInputBindingDescription Binding{.binding = 0, .stride = sizeof(FDrawVertex), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription Attributes[] = {
        {.location = 0, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(FDrawVertex, Position)},
        {.location = 1, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(FDrawVertex, TextureCoordinate)},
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
    const VkPipelineInputAssemblyStateCreateInfo Assembly{.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    const VkPipelineViewportStateCreateInfo Viewport{.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1};
    const VkPipelineRasterizationStateCreateInfo Rasterization{.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE, .lineWidth = 1.0f};
    const VkPipelineMultisampleStateCreateInfo Multisample{.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};

    // Over what is there, by the source's alpha; or added to it, by the source's alpha
    const VkPipelineColorBlendAttachmentState Blend{
        .blendEnable = VK_TRUE,
        .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
        .dstColorBlendFactor = bLayers ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorBlendOp = VK_BLEND_OP_ADD,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };
    const VkPipelineColorBlendStateCreateInfo BlendState{.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &Blend};
    const VkDynamicState DynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    const VkPipelineDynamicStateCreateInfo Dynamic{.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = DynamicStates};
    const VkPipelineRenderingCreateInfo RenderingInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .colorAttachmentCount = 1, .pColorAttachmentFormats = &ColorFormat};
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

void MVulkanFrames::Reserve(VkBuffer& Buffer, VmaAllocation& Memory, void*& Data, VkDeviceSize& Capacity, VkDeviceSize Bytes, VkBufferUsageFlags Usage, VmaAllocationCreateFlags Access)
{
    if (Capacity >= Bytes)
    {
        return;
    }
    Device.ReleaseLater(Buffer, Memory);
    Buffer = VK_NULL_HANDLE;
    Memory = nullptr;
    Data = nullptr;
    Capacity = 0;

    // Room to grow, so a busier frame rarely makes a new buffer
    const VkDeviceSize NewCapacity = FMath::Max<VkDeviceSize>(Bytes + Bytes / 2, 64 * 1024);
    const VkBufferCreateInfo BufferInfo{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = NewCapacity, .usage = Usage};
    const VmaAllocationCreateInfo MemoryInfo{.flags = Access, .usage = VMA_MEMORY_USAGE_AUTO};
    VmaAllocationInfo Info{};
    const VkResult Result = vmaCreateBuffer(Device.GetAllocator(), &BufferInfo, &MemoryInfo, &Buffer, &Memory, &Info);
    ENGINE_CHECKF(Result == VK_SUCCESS, "Cannot create a {} byte GPU buffer.", NewCapacity);
    Data = Info.pMappedData;
    Capacity = NewCapacity;
}

void MVulkanFrames::RecordPasses(VkCommandBuffer Commands, FFrameSlot& Slot, const FDrawList& List)
{
    const VkDescriptorSet TextureSet = Device.GetTextureSet();
    const VkDeviceSize Offset = 0;

    // How many scenes each target has had this frame, by its serial: a view is named by its target and its order there
    TMap<uint64, int32> ScenesOfTarget;
    for (const FDrawPass& Pass : List.Passes)
    {
        if (Pass.Batches.IsEmpty() && !Pass.Clear.IsSet() && !Pass.Scene.IsSet())
        {
            continue;
        }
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
        const VkRenderingInfo Rendering{.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, Target.Extent}, .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &Attachment};
        Device.BeginLabel(Commands, Pass.Target != nullptr ? "Render target" : "Frame");
        vkCmdBeginRendering(Commands, &Rendering);
        if (Pass.Scene.IsSet())
        {
            BeginZone(Commands, "GPU.Tonemap");
            Scene->Composite(Commands, *this, Pass.Scene.GetValue(), ViewKey);
            EndZone(Commands);
        }
        VkPipeline Bound = Pipeline;
        vkCmdBindPipeline(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, Bound);
        vkCmdBindDescriptorSets(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, PipelineLayout, 0, 1, &TextureSet, 0, nullptr);
        vkCmdBindVertexBuffers(Commands, 0, 1, &Slot.Vertices, &Offset);
        vkCmdBindIndexBuffer(Commands, Slot.Indices, 0, VK_INDEX_TYPE_UINT32);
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
            const int32 Left = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.X), 0, static_cast<int32>(Target.Extent.width));
            const int32 Top = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.Y), 0, static_cast<int32>(Target.Extent.height));
            const int32 Right = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.X + Size.X), Left, static_cast<int32>(Target.Extent.width));
            const int32 Bottom = FMath::Clamp(static_cast<int32>(Batch.ViewportPosition.Y + Size.Y), Top, static_cast<int32>(Target.Extent.height));
            const VkRect2D Scissor{{Left, Top}, {static_cast<uint32>(Right - Left), static_cast<uint32>(Bottom - Top)}};
            vkCmdSetScissor(Commands, 0, 1, &Scissor);

            const FSpriteConstants Constants{.Scale = {2.0f / Size.X, 2.0f / Size.Y}, .Offset = {-1.0f, -1.0f}};
            vkCmdPushConstants(Commands, PipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Constants), &Constants);
            vkCmdDrawIndexed(Commands, Batch.IndexCount, 1, Batch.FirstIndex, 0, 0);
            CountDraws(1);
        }

        // The scene's shapes on top come last, over the 2D drawing too
        if (Pass.Scene.IsSet())
        {
            Scene->DrawForeground(Commands, *this, Pass.Scene.GetValue(), ViewKey);
        }
        vkCmdEndRendering(Commands);
        Device.EndLabel(Commands);

        // A drawn target is ready to be read, by later passes or the UI
        if (Pass.Target != nullptr)
        {
            const FGpuAccess Read[] = {{.Image = &Target, .Use = EGpuUse::ShaderRead}};
            FVulkanBarriers::Use(Commands, FrameNumber, Read);
        }
    }
}

void MVulkanFrames::TraceTimes(const FFrameSlot& Slot)
{
    if (Slot.NextQuery == 0)
    {
        return;
    }
    uint64 Ticks[MaxQueries] = {};
    if (vkGetQueryPoolResults(Device.GetDevice(), Slot.Queries, 0, Slot.NextQuery, sizeof(Ticks), Ticks, sizeof(uint64), VK_QUERY_RESULT_64_BIT) != VK_SUCCESS)
    {
        return;
    }

    // GPU ticks to the trace clock: matched to the CPU clock when the GPU can, otherwise the frame starts when it was submitted
    uint64 ReferenceTicks = Ticks[0];
    int64 ReferenceNanoseconds = static_cast<int64>(Slot.SubmitNanoseconds);
    if (const TOptional<int64> Calibrated = Device.GetTraceOffset(ReferenceTicks); Calibrated.IsSet())
    {
        ReferenceNanoseconds = Calibrated.GetValue();
    }
    const double Period = Device.GetTimestampPeriod();
    const auto ToTrace = [ReferenceTicks, ReferenceNanoseconds, Period](uint64 Tick)
    {
        const double Nanoseconds = static_cast<double>(ReferenceNanoseconds) + static_cast<double>(static_cast<int64>(Tick - ReferenceTicks)) * Period;
        return static_cast<uint64>(FMath::Max(Nanoseconds, 0.0));
    };
    for (const FZone& Zone : Slot.Zones)
    {
        FTrace::AddGpuZone(Slot.TraceFrame, Zone.Name, ToTrace(Ticks[Zone.StartQuery]), ToTrace(Ticks[Zone.EndQuery]), Zone.Depth);
    }
}
