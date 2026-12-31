#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Rendering/Types/FRendererDesc.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

#include <chrono>
#if defined(_WIN32)
    #include <windows.h>
#endif

static constexpr FLogCategory LogVulkan = FLogCategory("Vulkan");

TResult<TUniquePtr<MVulkanDevice>> MVulkanDevice::Create(SDL_Window* Window, const FRendererDesc& Desc)
{
    if (volkInitialize() != VK_SUCCESS)
    {
        return MakeError("Cannot find Vulkan: install a graphics driver with Vulkan 1.3.");
    }
    TUniquePtr<MVulkanDevice> Device(new MVulkanDevice());
    ENGINE_RETURN_IF_ERROR(Device->CreateInstance(Window, Desc.bValidation));
    if (Window != nullptr && !SDL_Vulkan_CreateSurface(Window, Device->Instance, nullptr, &Device->Surface))
    {
        return MakeError("Cannot create the window's Vulkan surface: {}.", SDL_GetError());
    }
    ENGINE_RETURN_IF_ERROR(Device->PickPhysicalDevice(Desc.bOnlyBase));
    ENGINE_RETURN_IF_ERROR(Device->CreateDevice());
    ENGINE_RETURN_IF_ERROR(Device->CreateSharedObjects());
    LLogLibrary::Info(LogVulkan, "Using {} through Vulkan 1.3{}{}.", Device->Name, Device->bDrawsScenes ? "" : ", for 2D only",
        Device->Surface == VK_NULL_HANDLE ? ", with no window to show" : "");
    return Device;
}

MVulkanDevice::~MVulkanDevice()
{
    if (Device != VK_NULL_HANDLE)
    {
        vkDeviceWaitIdle(Device);
        CollectGarbage(UINT64_MAX);
        Pipelines.Reset();
        vkDestroyCommandPool(Device, ImmediatePool, nullptr);
        vkDestroyDescriptorPool(Device, TexturePool, nullptr);
        vkDestroyDescriptorSetLayout(Device, TextureLayout, nullptr);
        vkDestroySampler(Device, Sampler, nullptr);
        vkDestroySampler(Device, RepeatSampler, nullptr);
        vkDestroySampler(Device, SharpSampler, nullptr);
        vkDestroySampler(Device, SharpRepeatSampler, nullptr);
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

void MVulkanDevice::PrepareAway()
{
    vkDeviceWaitIdle(Device);
    Pipelines->Save();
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
    VkCalibratedTimestampInfoKHR Infos[2];
    Infos[0].sType = VK_STRUCTURE_TYPE_CALIBRATED_TIMESTAMP_INFO_KHR;
    Infos[0].timeDomain = VK_TIME_DOMAIN_DEVICE_KHR;
    Infos[1].sType = VK_STRUCTURE_TYPE_CALIBRATED_TIMESTAMP_INFO_KHR;
    Infos[1].timeDomain = CpuDomain;
    uint64 Timestamps[2] = {};
    uint64 Deviation = 0;
    const uint64 TraceNow = LTraceLibrary::Now();
    const int64 SteadyNow =
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count();
    if (vkGetCalibratedTimestampsKHR(Device, 2, Infos, Timestamps, &Deviation) != VK_SUCCESS)
    {
        return {};
    }
    // The CPU clock's reading as trace time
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

bool MVulkanDevice::IsDepthFormat(VkFormat Format)
{
    return Format == VK_FORMAT_D32_SFLOAT || Format == VK_FORMAT_D16_UNORM || Format == VK_FORMAT_D24_UNORM_S8_UINT
        || Format == VK_FORMAT_D32_SFLOAT_S8_UINT;
}

bool MVulkanDevice::IsNumberFormat(VkFormat Format)
{
    return Format == VK_FORMAT_R32_UINT || Format == VK_FORMAT_R32G32_UINT;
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
    VkDebugUtilsObjectNameInfoEXT Info;
    Info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
    Info.objectType = Type;
    Info.objectHandle = Handle;
    Info.pObjectName = Text.GetCStr();
    vkSetDebugUtilsObjectNameEXT(Device, &Info);
}

void MVulkanDevice::BeginLabel(VkCommandBuffer Commands, const char* Label) const
{
    if (bDebugUtils)
    {
        VkDebugUtilsLabelEXT Info;
        Info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
        Info.pLabelName = Label;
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
    const VkCommandBuffer Commands = MakeCommands(ImmediatePool);
    if (Commands == VK_NULL_HANDLE)
    {
        return MakeError("Cannot allocate a Vulkan command buffer.");
    }
    BeginCommands(Commands);
    Record(Commands);

    // What the work wrote is seen by every later use of it on the GPU
    VkMemoryBarrier2 Written;
    Written.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    Written.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    Written.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT;
    Written.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    Written.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
    LVulkanBarriersLibrary::Record(
        Commands, TArrayView<const VkMemoryBarrier2>(&Written, 1), TArrayView<const VkImageMemoryBarrier2>());
    vkEndCommandBuffer(Commands);

    VkFenceCreateInfo FenceInfo;
    FenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    VkFence Fence = VK_NULL_HANDLE;
    vkCreateFence(Device, &FenceInfo, nullptr, &Fence);
    VkCommandBufferSubmitInfo CommandInfo;
    CommandInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    CommandInfo.commandBuffer = Commands;
    VkSubmitInfo2 SubmitInfo;
    SubmitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    SubmitInfo.commandBufferInfoCount = 1;
    SubmitInfo.pCommandBufferInfos = &CommandInfo;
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

VkCommandPool MVulkanDevice::MakeCommandPool() const
{
    VkCommandPoolCreateInfo PoolInfo;
    PoolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    PoolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    PoolInfo.queueFamilyIndex = QueueFamily;
    VkCommandPool Pool = VK_NULL_HANDLE;
    const VkResult Result = vkCreateCommandPool(Device, &PoolInfo, nullptr, &Pool);
    return Result == VK_SUCCESS ? Pool : VK_NULL_HANDLE;
}

VkCommandBuffer MVulkanDevice::MakeCommands(VkCommandPool Pool) const
{
    VkCommandBufferAllocateInfo AllocateInfo;
    AllocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    AllocateInfo.commandPool = Pool;
    AllocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    AllocateInfo.commandBufferCount = 1;
    VkCommandBuffer Commands = VK_NULL_HANDLE;
    const VkResult Result = vkAllocateCommandBuffers(Device, &AllocateInfo, &Commands);
    return Result == VK_SUCCESS ? Commands : VK_NULL_HANDLE;
}

void MVulkanDevice::BeginCommands(VkCommandBuffer Commands)
{
    VkCommandBufferBeginInfo BeginInfo;
    BeginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    BeginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(Commands, &BeginInfo);
}

VkSemaphore MVulkanDevice::MakeSemaphore() const
{
    VkSemaphoreCreateInfo SemaphoreInfo;
    SemaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkSemaphore Semaphore = VK_NULL_HANDLE;
    const VkResult Result = vkCreateSemaphore(Device, &SemaphoreInfo, nullptr, &Semaphore);
    return Result == VK_SUCCESS ? Semaphore : VK_NULL_HANDLE;
}

VKAPI_ATTR VkBool32 VKAPI_CALL MVulkanDevice::OnValidationMessage(VkDebugUtilsMessageSeverityFlagBitsEXT Severity,
    VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT* Data, void*)
{
    if (Severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)
    {
        LLogLibrary::Error(LogVulkan, "{}", Data->pMessage);
    }
    else
    {
        LLogLibrary::Warning(LogVulkan, "{}", Data->pMessage);
    }
    return VK_FALSE;
}
