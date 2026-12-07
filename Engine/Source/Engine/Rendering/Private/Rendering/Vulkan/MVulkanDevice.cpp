#include "Rendering/Vulkan/MVulkanDevice.h"

#include "Profiling/Library/FTrace.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

#include <chrono>
#if defined(_WIN32)
    #include <windows.h>
#endif

static constexpr FLogCategory LogVulkan{"Vulkan"};

TResult<TUniquePtr<MVulkanDevice>> MVulkanDevice::Create(SDL_Window* Window, bool bValidation)
{
    if (volkInitialize() != VK_SUCCESS)
    {
        return MakeError("Cannot find Vulkan: install a graphics driver with Vulkan 1.3.");
    }
    TUniquePtr<MVulkanDevice> Device(new MVulkanDevice());
    if (const TResult<void> Result = Device->CreateInstance(Window, bValidation); Result.IsError())
    {
        return Result.GetError();
    }
    if (Window != nullptr && !SDL_Vulkan_CreateSurface(Window, Device->Instance, nullptr, &Device->Surface))
    {
        return MakeError("Cannot create the window's Vulkan surface: {}.", SDL_GetError());
    }
    if (const TResult<void> Result = Device->PickPhysicalDevice(); Result.IsError())
    {
        return Result.GetError();
    }
    if (const TResult<void> Result = Device->CreateDevice(); Result.IsError())
    {
        return Result.GetError();
    }
    if (const TResult<void> Result = Device->CreateSharedObjects(); Result.IsError())
    {
        return Result.GetError();
    }
    FLog::Info(LogVulkan, "Using {} through Vulkan 1.3{}.", Device->Name,
        Device->Surface == VK_NULL_HANDLE ? ", with no window to show" : "");
    return Device;
}

MVulkanDevice::~MVulkanDevice()
{
    if (Device != VK_NULL_HANDLE)
    {
        vkDeviceWaitIdle(Device);
        CollectGarbage(UINT64_MAX);
        for (TUniquePtr<FMeshPage>& Page : MeshPages)
        {
            DestroyMeshPage(*Page);
        }
        MeshPages.Clear();
        ReleaseLater(MoveTemp(MaterialBuffer));
        CollectGarbage(UINT64_MAX);
        if (MaterialSpace != VK_NULL_HANDLE)
        {
            vmaClearVirtualBlock(MaterialSpace);
            vmaDestroyVirtualBlock(MaterialSpace);
        }
        vkDestroyCommandPool(Device, ImmediatePool, nullptr);
        vkDestroyDescriptorPool(Device, TexturePool, nullptr);
        vkDestroyDescriptorSetLayout(Device, TextureLayout, nullptr);
        vkDestroySampler(Device, Sampler, nullptr);
        vkDestroySampler(Device, RepeatSampler, nullptr);
        vkDestroySampler(Device, ShadowSampler, nullptr);
        if (Allocator != nullptr)
        {
            vmaDestroyAllocator(Allocator);
        }
        vkDestroyDevice(Device, nullptr);
    }
    if (Instance != VK_NULL_HANDLE)
    {
        if (Surface != VK_NULL_HANDLE)
        {
            vkDestroySurfaceKHR(Instance, Surface, nullptr);
        }
        if (Messenger != VK_NULL_HANDLE)
        {
            vkDestroyDebugUtilsMessengerEXT(Instance, Messenger, nullptr);
        }
        vkDestroyInstance(Instance, nullptr);
    }
}

TOptional<int64> MVulkanDevice::GetTraceOffset(uint64& OutGpuTicks) const
{
    if (!bCalibratedTimestamps)
    {
        return {};
    }
#if defined(_WIN32)
    static constexpr VkTimeDomainKHR CpuDomain = VK_TIME_DOMAIN_QUERY_PERFORMANCE_COUNTER_KHR;
#else
    static constexpr VkTimeDomainKHR CpuDomain = VK_TIME_DOMAIN_CLOCK_MONOTONIC_KHR;
#endif
    const VkCalibratedTimestampInfoKHR Infos[] = {
        {.sType = VK_STRUCTURE_TYPE_CALIBRATED_TIMESTAMP_INFO_KHR, .timeDomain = VK_TIME_DOMAIN_DEVICE_KHR},
        {.sType = VK_STRUCTURE_TYPE_CALIBRATED_TIMESTAMP_INFO_KHR, .timeDomain = CpuDomain},
    };
    uint64 Timestamps[2] = {};
    uint64 Deviation = 0;
    const uint64 TraceNow = FTrace::Now();
    const int64 SteadyNow =
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count();
    if (vkGetCalibratedTimestampsKHR(Device, 2, Infos, Timestamps, &Deviation) != VK_SUCCESS)
    {
        return {};
    }
    // The CPU clock's reading as trace time: the trace clock counts from its own start on the same clock
#if defined(_WIN32)
    LARGE_INTEGER Frequency;
    QueryPerformanceFrequency(&Frequency);
    const int64 CpuNanoseconds =
        static_cast<int64>(static_cast<double>(Timestamps[1]) * 1.0e9 / static_cast<double>(Frequency.QuadPart));
#else
    const int64 CpuNanoseconds = static_cast<int64>(Timestamps[1]);
#endif
    OutGpuTicks = Timestamps[0];
    return CpuNanoseconds - (SteadyNow - static_cast<int64>(TraceNow));
}

void MVulkanDevice::TransitionImage(
    VkCommandBuffer Commands, VkImage Image, VkImageLayout Old, VkImageLayout New, VkImageAspectFlags Aspect)
{
    // Everything before finishes before anything after starts: simple, and enough for a few passes a frame
    const VkImageMemoryBarrier2 Barrier{
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
        .oldLayout = Old,
        .newLayout = New,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = Image,
        .subresourceRange = {Aspect, 0, VK_REMAINING_MIP_LEVELS, 0, 1},
    };
    const VkDependencyInfo Dependency{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &Barrier};
    vkCmdPipelineBarrier2(Commands, &Dependency);
}

bool MVulkanDevice::IsDepthFormat(VkFormat Format)
{
    return Format == VK_FORMAT_D32_SFLOAT || Format == VK_FORMAT_D16_UNORM || Format == VK_FORMAT_D24_UNORM_S8_UINT
        || Format == VK_FORMAT_D32_SFLOAT_S8_UINT;
}

VkImageAspectFlags MVulkanDevice::GetAspect(VkFormat Format)
{
    return IsDepthFormat(Format) ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
}

void MVulkanDevice::SetName(VkObjectType Type, uint64 Handle, FStringView Label) const
{
    if (!bDebugUtils)
    {
        return;
    }
    const FString Text(Label);
    const VkDebugUtilsObjectNameInfoEXT Info{.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT,
        .objectType = Type,
        .objectHandle = Handle,
        .pObjectName = Text.GetCStr()};
    vkSetDebugUtilsObjectNameEXT(Device, &Info);
}

void MVulkanDevice::BeginLabel(VkCommandBuffer Commands, const char* Label) const
{
    if (bDebugUtils)
    {
        const VkDebugUtilsLabelEXT Info{.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT, .pLabelName = Label};
        vkCmdBeginDebugUtilsLabelEXT(Commands, &Info);
    }
}

void MVulkanDevice::EndLabel(VkCommandBuffer Commands) const
{
    if (bDebugUtils)
    {
        vkCmdEndDebugUtilsLabelEXT(Commands);
    }
}

TResult<void> MVulkanDevice::SubmitNow(const TFunction<void(VkCommandBuffer)>& Record)
{
    const VkCommandBufferAllocateInfo AllocateInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = ImmediatePool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1};
    VkCommandBuffer Commands = VK_NULL_HANDLE;
    if (vkAllocateCommandBuffers(Device, &AllocateInfo, &Commands) != VK_SUCCESS)
    {
        return MakeError("Cannot allocate a Vulkan command buffer.");
    }
    const VkCommandBufferBeginInfo BeginInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    vkBeginCommandBuffer(Commands, &BeginInfo);
    Record(Commands);

    // What the work wrote is seen by every later use of it on the GPU
    const VkMemoryBarrier2 Written{
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
    };
    const VkDependencyInfo Dependency{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &Written};
    vkCmdPipelineBarrier2(Commands, &Dependency);
    vkEndCommandBuffer(Commands);

    const VkFenceCreateInfo FenceInfo{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence Fence = VK_NULL_HANDLE;
    vkCreateFence(Device, &FenceInfo, nullptr, &Fence);
    const VkCommandBufferSubmitInfo CommandInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, .commandBuffer = Commands};
    const VkSubmitInfo2 SubmitInfo{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2, .commandBufferInfoCount = 1, .pCommandBufferInfos = &CommandInfo};
    const VkResult Submitted = vkQueueSubmit2(Queue, 1, &SubmitInfo, Fence);
    if (Submitted == VK_SUCCESS)
    {
        vkWaitForFences(Device, 1, &Fence, VK_TRUE, UINT64_MAX);
    }
    vkDestroyFence(Device, Fence, nullptr);
    vkFreeCommandBuffers(Device, ImmediatePool, 1, &Commands);
    if (Submitted != VK_SUCCESS)
    {
        return MakeError("Cannot submit GPU work: Vulkan error {}.", static_cast<int32>(Submitted));
    }
    return {};
}

VKAPI_ATTR VkBool32 VKAPI_CALL MVulkanDevice::OnValidationMessage(VkDebugUtilsMessageSeverityFlagBitsEXT Severity,
    VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT* Data, void*)
{
    if (Severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)
    {
        FLog::Error(LogVulkan, "{}", Data->pMessage);
    }
    else
    {
        FLog::Warning(LogVulkan, "{}", Data->pMessage);
    }
    return VK_FALSE;
}
