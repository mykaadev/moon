#include "Rendering/Vulkan/Objects/MVulkanFrames.h"

#include "Assets/Images/Types/FImage.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Types/RenderingTypes.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFlatLights.h"
#include "Rendering/Vulkan/Objects/MVulkanFlatPosts.h"
#include "Rendering/Vulkan/Objects/MVulkanFramePipelines.h"
#include "Rendering/Vulkan/Objects/MVulkanScene.h"
#include "Rendering/Vulkan/Objects/MVulkanSwapchain.h"
#include "Rendering/Vulkan/Objects/MVulkanTiles.h"

#include "Core/Profiling/Libraries/LTraceLibrary.h"

#include <imgui.h>
#include <imgui_impl_vulkan.h>

#include <cstring>

static constexpr FLogCategory LogVulkanFrames = FLogCategory("Vulkan");

// The most textures the UI shows at once, such as asset thumbnails
static constexpr uint32 MaxUITextures = 2048;

// The smallest frame vertex, index and read-back buffer, so the first frames do not regrow them
static constexpr VkDeviceSize MinFrameBufferBytes = 64 * 1024;

TResult<TUniquePtr<MVulkanFrames>> MVulkanFrames::Create(
    MVulkanDevice& InDevice, const MVulkanAssetStore& Meshes, MVulkanSwapchain* InSwapchain)
{
    TUniquePtr<MVulkanFrames> Frames(new MVulkanFrames(InDevice, InSwapchain));
    ENGINE_RETURN_IF_ERROR(Frames->CreateObjects(Meshes));
    return Frames;
}

MVulkanFrames::MVulkanFrames(MVulkanDevice& InDevice, MVulkanSwapchain* InSwapchain)
    : Device(InDevice), Swapchain(InSwapchain), FlatLights(MakeUnique<MVulkanFlatLights>(InDevice)), FlatPosts(MakeUnique<MVulkanFlatPosts>(InDevice)), Tiles(MakeUnique<MVulkanTiles>(InDevice))
{
}

MVulkanFrames::~MVulkanFrames()
{
    const VkDevice Handle = Device.GetDevice();
    vkDeviceWaitIdle(Handle);
    StopUI();
    Scene.Reset();
    FlatLights.Reset();
    FlatPosts.Reset();
    Tiles.Reset();
    Pipelines.Reset();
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
    Current = static_cast<int32>(FrameNumber % FramesInFlight);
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
    FlatLights->ReleaseUnused(FrameNumber);
    FlatPosts->ReleaseUnused(FrameNumber);
    (void)Pipelines->TakeReloaded();
    Scene->UseReloaded();
    Slot.FrameNumber = FrameNumber;
    AcquiredImage.Reset();

    Size.width = LMathLibrary::Max(Size.width, 1u);
    Size.height = LMathLibrary::Max(Size.height, 1u);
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
    FlatLights->Upload(Current, List);
    Tiles->Upload(Current, List);

    vkResetCommandPool(Device.GetDevice(), Slot.Pool, 0);
    const VkCommandBuffer Commands = Slot.Commands;
    MVulkanDevice::BeginCommands(Commands);
    Slot.Zones.Clear();
    Slot.OpenZones.Clear();
    Slot.NextQuery = 0;
    Counts = {};
    if (Device.CanTimestamp())
    {
        vkCmdResetQueryPool(Commands, Slot.Queries, 0, MaxQueries);
    }
    {
        const MGpuZone FrameZone(*this, Commands, "GPU.Frame");
        if (Device.HasCopies())
        {
            const MGpuZone UploadZone(*this, Commands, "GPU.Upload");
            for (TUniquePtr<FVulkanBuffer>& Copied : Device.RecordCopies(Commands))
            {
                Device.ReleaseLater(MoveTemp(Copied));
            }
        }
        {
            ENGINE_TRACE_SCOPE("Render.Record");
            {
                const MGpuZone DrawZone(*this, Commands, "GPU.Draw");
                RecordPasses(Commands, Slot, List);
            }
            const MGpuZone UIZone(*this, Commands, "GPU.UI");
            RecordUI(Commands, UI);
        }
        const MGpuZone CopyZone(*this, Commands, "GPU.Copy");
        RecordCopyToWindow(Commands, Slot);
        if (bReadBack)
        {
            RecordReadBack(Commands);
        }
    }
    vkEndCommandBuffer(Commands);
    SubmitCommands(Slot);

    ENGINE_TRACE_COUNTER("Render.GpuDraws", Counts.GpuDraws);
    ENGINE_TRACE_COUNTER("Render.MaskedShadowDraws", Counts.MaskedShadowDraws);
}

void MVulkanFrames::UploadDrawList(FFrameSlot& Slot, const FDrawList& List)
{
    const VkDeviceSize VertexBytes = LMathLibrary::Max<VkDeviceSize>(
        static_cast<VkDeviceSize>(List.Vertices.Num()) * sizeof(FDrawVertex), MinFrameBufferBytes);
    const VkDeviceSize IndexBytes =
        LMathLibrary::Max<VkDeviceSize>(static_cast<VkDeviceSize>(List.Indices.Num()) * sizeof(uint32), MinFrameBufferBytes);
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
    LVulkanBarriersLibrary::Use(Commands, FrameNumber, FGpuAccess(*FrameImage, EGpuUse::ColorTarget));
    LVulkanPipelinesLibrary::BeginRendering(Commands, VkRect2D(VkOffset2D(0, 0), FrameImage->Extent), FrameImage->View,
        VK_NULL_HANDLE, VK_ATTACHMENT_LOAD_OP_LOAD);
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
    LVulkanBarriersLibrary::Use(Commands, FrameNumber, FGpuAccess(*FrameImage, EGpuUse::TransferRead));
    LVulkanBarriersLibrary::UseUntracked(Commands, Target, EGpuUse::None, EGpuUse::TransferWrite);

    // Each region starts at the image's corner
    const VkExtent2D SourceSize = FrameImage->Extent;
    VkImageBlit Region;
    Region.srcSubresource = VkImageSubresourceLayers(VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1);
    Region.srcOffsets[1] = VkOffset3D(static_cast<int32>(SourceSize.width), static_cast<int32>(SourceSize.height), 1);
    Region.dstSubresource = Region.srcSubresource;
    Region.dstOffsets[1] = VkOffset3D(static_cast<int32>(TargetSize.width), static_cast<int32>(TargetSize.height), 1);
    vkCmdBlitImage(Commands, FrameImage->Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, Target,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &Region, VK_FILTER_LINEAR);
    LVulkanBarriersLibrary::UseUntracked(Commands, Target, EGpuUse::TransferWrite, EGpuUse::Present);
}

void MVulkanFrames::RecordReadBack(VkCommandBuffer Commands)
{
    const VkDeviceSize Bytes = static_cast<VkDeviceSize>(FrameImage->Extent.width) * FrameImage->Extent.height * 4;
    if (!ReadBackBuffer.IsValid() || ReadBackBuffer->Size < Bytes)
    {
        Device.ReleaseLater(MoveTemp(ReadBackBuffer));
        const VkDeviceSize Grown = LMathLibrary::Max<VkDeviceSize>(Bytes + Bytes / 2, MinFrameBufferBytes);
        TResult<TUniquePtr<FVulkanBuffer>> Created = Device.CreateReadBackBuffer(Grown, "Frame read-back");
        ENGINE_CHECKF(Created.IsOk(), "{}", Created.GetError().Message);
        ReadBackBuffer = Created.StealValue();
    }
    LVulkanBarriersLibrary::Use(Commands, FrameNumber, FGpuAccess(*FrameImage, EGpuUse::TransferRead));
    VkBufferImageCopy Region;
    Region.imageSubresource = VkImageSubresourceLayers(VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1);
    Region.imageExtent = VkExtent3D(FrameImage->Extent.width, FrameImage->Extent.height, 1);
    vkCmdCopyImageToBuffer(
        Commands, FrameImage->Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, ReadBackBuffer->Buffer, 1, &Region);
}

void MVulkanFrames::SubmitCommands(FFrameSlot& Slot)
{
    const bool bWindow = AcquiredImage.IsSet();
    VkCommandBufferSubmitInfo CommandInfo;
    CommandInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    CommandInfo.commandBuffer = Slot.Commands;
    VkSemaphoreSubmitInfo WaitInfo;
    WaitInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    WaitInfo.semaphore = Slot.ImageReady;
    WaitInfo.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    VkSemaphoreSubmitInfo SignalInfo;
    SignalInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    SignalInfo.semaphore = bWindow ? Swapchain->GetDoneSemaphore(AcquiredImage.GetValue()) : VK_NULL_HANDLE;
    SignalInfo.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    VkSubmitInfo2 SubmitInfo;
    SubmitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    SubmitInfo.waitSemaphoreInfoCount = bWindow ? 1u : 0u;
    SubmitInfo.pWaitSemaphoreInfos = &WaitInfo;
    SubmitInfo.commandBufferInfoCount = 1;
    SubmitInfo.pCommandBufferInfos = &CommandInfo;
    SubmitInfo.signalSemaphoreInfoCount = bWindow ? 1u : 0u;
    SubmitInfo.pSignalSemaphoreInfos = &SignalInfo;
    VkResult Result = VK_SUCCESS;
    {
        ENGINE_TRACE_SCOPE("Render.Submit");
        Result = vkQueueSubmit2(Device.GetQueue(), 1, &SubmitInfo, Slot.Done);
    }
    if (Result != VK_SUCCESS)
    {
        LLogLibrary::Error(LogVulkanFrames, "Cannot submit the frame: Vulkan error {}.", static_cast<int32>(Result));
        bStopped = true;
        return;
    }
    Slot.bTimed = Device.CanTimestamp();
    Slot.TraceFrame = LTraceLibrary::GetFrameIndex();
    Slot.SubmitNanoseconds = LTraceLibrary::Now();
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
        LLogLibrary::Warning(LogVulkanFrames, "A frame has more than {} timed GPU regions; the GPU track leaves out the rest.",
            MaxQueries / 2);
    }
    if (bTimed)
    {
        vkCmdWriteTimestamp2(Commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, Slot.Queries, Slot.NextQuery);
        FZone Zone;
        Zone.Name = Name;
        Zone.StartQuery = Slot.NextQuery;
        Zone.EndQuery = Slot.NextQuery + 1;
        Zone.Depth = Slot.OpenZones.Num();
        Slot.Zones.Add(Zone);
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
    if (!ReadBackBuffer.IsValid() || bStopped)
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
    if (AcquiredImage.IsSet() && !bStopped)
    {
        ENGINE_TRACE_SCOPE("Render.QueuePresent");
        Swapchain->Present(AcquiredImage.GetValue());
        AcquiredImage.Reset();
    }
}

TResult<void> MVulkanFrames::StartUI()
{
    ImGui_ImplVulkan_InitInfo Info;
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
    VkPipelineRenderingCreateInfo& RenderingInfo = Info.PipelineInfoMain.PipelineRenderingCreateInfo;
    RenderingInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    RenderingInfo.colorAttachmentCount = 1;
    RenderingInfo.pColorAttachmentFormats = &ColorFormat;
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

TResult<void> MVulkanFrames::CreateObjects(const MVulkanAssetStore& Meshes)
{
    const VkDevice Handle = Device.GetDevice();
    for (FFrameSlot& Slot : Slots)
    {
        VkFenceCreateInfo FenceInfo;
        FenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        FenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        VkQueryPoolCreateInfo QueryInfo;
        QueryInfo.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        QueryInfo.queryType = VK_QUERY_TYPE_TIMESTAMP;
        QueryInfo.queryCount = MaxQueries;
        Slot.Pool = Device.MakeCommandPool();
        Slot.ImageReady = Device.MakeSemaphore();
        if (Slot.Pool == VK_NULL_HANDLE || Slot.ImageReady == VK_NULL_HANDLE
            || vkCreateFence(Handle, &FenceInfo, nullptr, &Slot.Done) != VK_SUCCESS
            || vkCreateQueryPool(Handle, &QueryInfo, nullptr, &Slot.Queries) != VK_SUCCESS)
        {
            return MakeError("Cannot create the objects of a frame.");
        }
        Slot.Commands = Device.MakeCommands(Slot.Pool);
        if (Slot.Commands == VK_NULL_HANDLE)
        {
            return MakeError("Cannot allocate a frame's command buffer.");
        }
    }
    TResult<TUniquePtr<MVulkanFramePipelines>> CreatedPipelines = MVulkanFramePipelines::Create(Device);
    ENGINE_RETURN_IF_ERROR(CreatedPipelines);
    Pipelines = CreatedPipelines.StealValue();
    TResult<TUniquePtr<MVulkanScene>> CreatedScene = MVulkanScene::Create(Device, Meshes);
    ENGINE_RETURN_IF_ERROR(CreatedScene);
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

    // GPU ticks to the trace clock: matched to the CPU clock when possible, else frame start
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
        return static_cast<uint64>(LMathLibrary::Max(Nanoseconds, 0.0));
    };
    for (const FZone& Zone : Slot.Zones)
    {
        LTraceLibrary::AddGpuZone(
            Slot.TraceFrame, Zone.Name, ToTrace(Ticks[Zone.StartQuery]), ToTrace(Ticks[Zone.EndQuery]), Zone.Depth);
    }
}
