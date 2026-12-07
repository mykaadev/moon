#include "Rendering/Vulkan/MVulkanFrames.h"

#include "Images/Data/FImage.h"
#include "Rendering/Data/FDrawList.h"
#include "Rendering/RenderingTypes.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanScene.h"
#include "Rendering/Vulkan/MVulkanSwapchain.h"

#include "Profiling/Library/FTrace.h"

#include "Shaders/Sprite.spv.h"

#include <imgui.h>
#include <imgui_impl_vulkan.h>

#include <cstring>

static constexpr FLogCategory LogVulkanFrames{"Vulkan"};

// The most textures the UI shows at once, such as asset thumbnails
static constexpr uint32 MaxUITextures = 2048;

// The smallest frame vertex, index and read-back buffer, so the first frames do not regrow them
static constexpr VkDeviceSize MinFrameBufferBytes = 64 * 1024;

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
        Device.ReleaseLater(MoveTemp(Slot.Vertices));
        Device.ReleaseLater(MoveTemp(Slot.Indices));
    }
    Device.ReleaseLater(MoveTemp(ReadBackBuffer));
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
        TResult<TUniquePtr<FVulkanImage>> Created = Device.CreateImage(Size.width, Size.height, ColorFormat,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, "Frame");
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
    vkResetFences(Device.GetDevice(), 1, &Slot.Done);
    UploadDrawList(Slot, List);

    vkResetCommandPool(Device.GetDevice(), Slot.Pool, 0);
    const VkCommandBuffer Commands = Slot.Commands;
    const VkCommandBufferBeginInfo BeginInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    vkBeginCommandBuffer(Commands, &BeginInfo);
    Slot.Zones.Clear();
    Slot.OpenZones.Clear();
    Slot.NextQuery = 0;
    Counts = {};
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
        BeginZone(Commands, "GPU.UI");
        RecordUI(Commands, UI);
        EndZone(Commands);
    }
    BeginZone(Commands, "GPU.Copy");
    RecordCopyToWindow(Commands, Slot);
    if (bReadBack)
    {
        RecordReadBack(Commands);
    }
    EndZone(Commands);
    EndZone(Commands);
    vkEndCommandBuffer(Commands);
    SubmitCommands(Slot);

    ENGINE_TRACE_COUNTER("Render.GpuDraws", Counts.GpuDraws);
    ENGINE_TRACE_COUNTER("Render.CascadesDrawn", Counts.CascadesDrawn);
    ENGINE_TRACE_COUNTER("Render.MaskedShadowDraws", Counts.MaskedShadowDraws);
    ENGINE_TRACE_COUNTER("Render.ShadowRegionsDrawn", Counts.ShadowRegionsDrawn);
    ENGINE_TRACE_COUNTER("Render.ShadowMovingCasters", Counts.ShadowMovingCasters);
}

void MVulkanFrames::UploadDrawList(FFrameSlot& Slot, const FDrawList& List)
{
    const VkDeviceSize VertexBytes = FMath::Max<VkDeviceSize>(
        static_cast<VkDeviceSize>(List.Vertices.Num()) * sizeof(FDrawVertex), MinFrameBufferBytes);
    const VkDeviceSize IndexBytes =
        FMath::Max<VkDeviceSize>(static_cast<VkDeviceSize>(List.Indices.Num()) * sizeof(uint32), MinFrameBufferBytes);
    Device.ReserveBuffer(Slot.Vertices, VertexBytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, true, "Frame vertices");
    Device.ReserveBuffer(Slot.Indices, IndexBytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, true, "Frame indices");
    if (!List.Vertices.IsEmpty())
    {
        std::memcpy(Slot.Vertices->Mapped, List.Vertices.GetData(),
            static_cast<size_t>(List.Vertices.Num()) * sizeof(FDrawVertex));
        std::memcpy(
            Slot.Indices->Mapped, List.Indices.GetData(), static_cast<size_t>(List.Indices.Num()) * sizeof(uint32));
        Device.FlushBuffer(*Slot.Vertices);
        Device.FlushBuffer(*Slot.Indices);
    }
}

void MVulkanFrames::RecordUI(VkCommandBuffer Commands, ImDrawData* UI)
{
    if (UI == nullptr || !bUIStarted)
    {
        return;
    }
    const FGpuAccess Drawn[] = {{.Image = FrameImage.Get(), .Use = EGpuUse::ColorTarget}};
    FVulkanBarriers::Use(Commands, FrameNumber, Drawn);
    const VkRenderingAttachmentInfo Attachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = FrameImage->View,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
    };
    const VkRenderingInfo Rendering{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, FrameImage->Extent},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &Attachment,
    };
    vkCmdBeginRendering(Commands, &Rendering);
    ImGui_ImplVulkan_RenderDrawData(UI, Commands);
    vkCmdEndRendering(Commands);
}

void MVulkanFrames::RecordCopyToWindow(VkCommandBuffer Commands, FFrameSlot& Slot)
{
    if (Swapchain == nullptr)
    {
        return;
    }
    uint32 WindowImage = 0;
    {
        ENGINE_TRACE_SCOPE("Render.Acquire");
        if (!Swapchain->Acquire(FrameImage->Extent, Slot.ImageReady, WindowImage))
        {
            return;
        }
    }
    AcquiredImage = WindowImage;
    const VkImage Target = Swapchain->GetImage(WindowImage);
    const VkExtent2D TargetSize = Swapchain->GetExtent();
    const FGpuAccess Copied[] = {{.Image = FrameImage.Get(), .Use = EGpuUse::TransferRead}};
    FVulkanBarriers::Use(Commands, FrameNumber, Copied);
    MVulkanDevice::TransitionImage(Commands, Target, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    const VkImageBlit Region{
        .srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .srcOffsets = {{0, 0, 0},
            {static_cast<int32>(FrameImage->Extent.width), static_cast<int32>(FrameImage->Extent.height), 1}},
        .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .dstOffsets = {{0, 0, 0}, {static_cast<int32>(TargetSize.width), static_cast<int32>(TargetSize.height), 1}},
    };
    vkCmdBlitImage(Commands, FrameImage->Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, Target,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &Region, VK_FILTER_LINEAR);
    MVulkanDevice::TransitionImage(
        Commands, Target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
}

void MVulkanFrames::RecordReadBack(VkCommandBuffer Commands)
{
    const VkDeviceSize Bytes = static_cast<VkDeviceSize>(FrameImage->Extent.width) * FrameImage->Extent.height * 4;
    if (!ReadBackBuffer.IsValid() || ReadBackBuffer->Size < Bytes)
    {
        Device.ReleaseLater(MoveTemp(ReadBackBuffer));
        const VkDeviceSize Grown = FMath::Max<VkDeviceSize>(Bytes + Bytes / 2, MinFrameBufferBytes);
        TResult<TUniquePtr<FVulkanBuffer>> Created = Device.CreateReadBackBuffer(Grown, "Frame read-back");
        ENGINE_CHECKF(Created.IsOk(), "{}", Created.GetError().Message);
        ReadBackBuffer = Created.StealValue();
    }
    const FGpuAccess Copied[] = {{.Image = FrameImage.Get(), .Use = EGpuUse::TransferRead}};
    FVulkanBarriers::Use(Commands, FrameNumber, Copied);
    const VkBufferImageCopy Region{
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageExtent = {FrameImage->Extent.width, FrameImage->Extent.height, 1},
    };
    vkCmdCopyImageToBuffer(
        Commands, FrameImage->Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, ReadBackBuffer->Buffer, 1, &Region);
}

void MVulkanFrames::SubmitCommands(FFrameSlot& Slot)
{
    const bool bWindow = AcquiredImage.IsSet();
    const VkCommandBufferSubmitInfo CommandInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, .commandBuffer = Slot.Commands};
    const VkSemaphoreSubmitInfo WaitInfo{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = Slot.ImageReady,
        .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
    };
    const VkSemaphoreSubmitInfo SignalInfo{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = bWindow ? Swapchain->GetDoneSemaphore(AcquiredImage.GetValue()) : VK_NULL_HANDLE,
        .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
    };
    const VkSubmitInfo2 SubmitInfo{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = bWindow ? 1u : 0u,
        .pWaitSemaphoreInfos = &WaitInfo,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &CommandInfo,
        .signalSemaphoreInfoCount = bWindow ? 1u : 0u,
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
        FLog::Warning(LogVulkanFrames, "A frame has more than {} timed GPU regions; the GPU track leaves out the rest.",
            MaxQueries / 2);
    }
    if (bTimed)
    {
        vkCmdWriteTimestamp2(Commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, Slot.Queries, Slot.NextQuery);
        Slot.Zones.Add({.Name = Name,
            .StartQuery = Slot.NextQuery,
            .EndQuery = Slot.NextQuery + 1,
            .Depth = Slot.OpenZones.Num()});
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
    if (!ReadBackBuffer.IsValid())
    {
        return MakeError("No frame was read back.");
    }
    vkWaitForFences(Device.GetDevice(), 1, &Slots[Current].Done, VK_TRUE, UINT64_MAX);
    Device.InvalidateBuffer(*ReadBackBuffer);
    FImage Image;
    Image.Width = static_cast<int32>(FrameImage->Extent.width);
    Image.Height = static_cast<int32>(FrameImage->Extent.height);
    Image.Pixels.SetNum(Image.Width * Image.Height * 4);
    std::memcpy(Image.Pixels.GetData(), ReadBackBuffer->Mapped, static_cast<size_t>(Image.Pixels.Num()));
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
    Info.PipelineInfoMain.PipelineRenderingCreateInfo =
        VkPipelineRenderingCreateInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
            .colorAttachmentCount = 1,
            .pColorAttachmentFormats = &ColorFormat};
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
        const VkCommandPoolCreateInfo PoolInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
            .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
            .queueFamilyIndex = Device.GetQueueFamily()};
        const VkFenceCreateInfo FenceInfo{
            .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, .flags = VK_FENCE_CREATE_SIGNALED_BIT};
        const VkSemaphoreCreateInfo SemaphoreInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        const VkQueryPoolCreateInfo QueryInfo{.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
            .queryType = VK_QUERY_TYPE_TIMESTAMP,
            .queryCount = MaxQueries};
        if (vkCreateCommandPool(Handle, &PoolInfo, nullptr, &Slot.Pool) != VK_SUCCESS
            || vkCreateFence(Handle, &FenceInfo, nullptr, &Slot.Done) != VK_SUCCESS
            || vkCreateSemaphore(Handle, &SemaphoreInfo, nullptr, &Slot.ImageReady) != VK_SUCCESS
            || vkCreateQueryPool(Handle, &QueryInfo, nullptr, &Slot.Queries) != VK_SUCCESS)
        {
            return MakeError("Cannot create the objects of a frame.");
        }
        const VkCommandBufferAllocateInfo AllocateInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool = Slot.Pool,
            .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            .commandBufferCount = 1};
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

void MVulkanFrames::TraceTimes(const FFrameSlot& Slot)
{
    if (Slot.NextQuery == 0)
    {
        return;
    }
    uint64 Ticks[MaxQueries] = {};
    if (vkGetQueryPoolResults(Device.GetDevice(), Slot.Queries, 0, Slot.NextQuery, sizeof(Ticks), Ticks, sizeof(uint64),
            VK_QUERY_RESULT_64_BIT)
        != VK_SUCCESS)
    {
        return;
    }

    // GPU ticks to the trace clock: matched to the CPU clock when the GPU can, otherwise the frame starts when it was
    // submitted
    uint64 ReferenceTicks = Ticks[0];
    int64 ReferenceNanoseconds = static_cast<int64>(Slot.SubmitNanoseconds);
    if (const TOptional<int64> Calibrated = Device.GetTraceOffset(ReferenceTicks); Calibrated.IsSet())
    {
        ReferenceNanoseconds = Calibrated.GetValue();
    }
    const double Period = Device.GetTimestampPeriod();
    const auto ToTrace = [ReferenceTicks, ReferenceNanoseconds, Period](uint64 Tick)
    {
        const double Nanoseconds = static_cast<double>(ReferenceNanoseconds)
            + static_cast<double>(static_cast<int64>(Tick - ReferenceTicks)) * Period;
        return static_cast<uint64>(FMath::Max(Nanoseconds, 0.0));
    };
    for (const FZone& Zone : Slot.Zones)
    {
        FTrace::AddGpuZone(
            Slot.TraceFrame, Zone.Name, ToTrace(Ticks[Zone.StartQuery]), ToTrace(Ticks[Zone.EndQuery]), Zone.Depth);
    }
}
