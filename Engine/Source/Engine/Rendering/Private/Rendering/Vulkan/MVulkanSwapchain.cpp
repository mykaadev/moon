#include "Rendering/Vulkan/MVulkanSwapchain.h"

#include "Rendering/Vulkan/MVulkanDevice.h"

static constexpr FLogCategory LogVulkan{"Vulkan"};

MVulkanSwapchain::MVulkanSwapchain(MVulkanDevice& InDevice)
    : Device(InDevice)
{
}

MVulkanSwapchain::~MVulkanSwapchain()
{
    vkDeviceWaitIdle(Device.GetDevice());
    DestroySemaphores();
    if (Swapchain != VK_NULL_HANDLE)
    {
        vkDestroySwapchainKHR(Device.GetDevice(), Swapchain, nullptr);
    }
}

bool MVulkanSwapchain::Acquire(VkExtent2D Size, VkSemaphore Ready, uint32& OutImage)
{
    if (Size.width == 0 || Size.height == 0)
    {
        return false;
    }
    if ((bStale || Size.width != Extent.width || Size.height != Extent.height) && !Recreate(Size))
    {
        return false;
    }
    const VkResult Result = vkAcquireNextImageKHR(Device.GetDevice(), Swapchain, UINT64_MAX, Ready, VK_NULL_HANDLE, &OutImage);
    if (Result == VK_ERROR_OUT_OF_DATE_KHR)
    {
        bStale = true;
        return false;
    }
    if (Result == VK_SUBOPTIMAL_KHR)
    {
        bStale = true;
    }
    else if (Result != VK_SUCCESS)
    {
        FLog::Warning(LogVulkan, "Cannot take the next window image: Vulkan error {}.", static_cast<int32>(Result));
        return false;
    }
    return true;
}

void MVulkanSwapchain::Present(uint32 Image)
{
    const VkSemaphore Done = GetDoneSemaphore(Image);
    const VkPresentInfoKHR Info{
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &Done,
        .swapchainCount = 1,
        .pSwapchains = &Swapchain,
        .pImageIndices = &Image,
    };
    const VkResult Result = vkQueuePresentKHR(Device.GetQueue(), &Info);
    if (Result == VK_ERROR_OUT_OF_DATE_KHR || Result == VK_SUBOPTIMAL_KHR)
    {
        bStale = true;
    }
    else if (Result != VK_SUCCESS)
    {
        FLog::Warning(LogVulkan, "Cannot show the frame: Vulkan error {}.", static_cast<int32>(Result));
    }
}

void MVulkanSwapchain::SetVSync(bool bEnabled)
{
    if (bVSync != bEnabled)
    {
        bVSync = bEnabled;
        bStale = true;
    }
}

bool MVulkanSwapchain::Recreate(VkExtent2D Size)
{
    const VkPhysicalDevice PhysicalDevice = Device.GetPhysicalDevice();
    const VkSurfaceKHR Surface = Device.GetSurface();
    VkSurfaceCapabilitiesKHR Capabilities{};
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(PhysicalDevice, Surface, &Capabilities);

    // The surface may fix the size; otherwise the window's
    VkExtent2D NewExtent = Capabilities.currentExtent;
    if (NewExtent.width == UINT32_MAX)
    {
        NewExtent.width = FMath::Clamp(Size.width, Capabilities.minImageExtent.width, Capabilities.maxImageExtent.width);
        NewExtent.height = FMath::Clamp(Size.height, Capabilities.minImageExtent.height, Capabilities.maxImageExtent.height);
    }
    if (NewExtent.width == 0 || NewExtent.height == 0)
    {
        return false;
    }
    if ((Capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) == 0)
    {
        FLog::Error(LogVulkan, "The window cannot take copied images, so nothing is shown.");
        return false;
    }

    // 8-bit color without conversion, as every texture and color in the engine is
    uint32 FormatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(PhysicalDevice, Surface, &FormatCount, nullptr);
    TArray<VkSurfaceFormatKHR> Formats;
    Formats.SetNum(static_cast<int32>(FormatCount));
    vkGetPhysicalDeviceSurfaceFormatsKHR(PhysicalDevice, Surface, &FormatCount, Formats.GetData());
    VkSurfaceFormatKHR Format = Formats.IsEmpty() ? VkSurfaceFormatKHR{VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR} : Formats[0];
    for (const VkSurfaceFormatKHR& Candidate : Formats)
    {
        if ((Candidate.format == VK_FORMAT_B8G8R8A8_UNORM || Candidate.format == VK_FORMAT_R8G8B8A8_UNORM) && Candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
        {
            Format = Candidate;
            break;
        }
    }

    // Waiting for the display shows every frame whole; without it, the fastest mode that never tears, then any
    uint32 ModeCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(PhysicalDevice, Surface, &ModeCount, nullptr);
    TArray<VkPresentModeKHR> Modes;
    Modes.SetNum(static_cast<int32>(ModeCount));
    vkGetPhysicalDeviceSurfacePresentModesKHR(PhysicalDevice, Surface, &ModeCount, Modes.GetData());
    VkPresentModeKHR Mode = VK_PRESENT_MODE_FIFO_KHR;
    if (!bVSync)
    {
        if (Modes.Contains(VK_PRESENT_MODE_MAILBOX_KHR))
        {
            Mode = VK_PRESENT_MODE_MAILBOX_KHR;
        }
        else if (Modes.Contains(VK_PRESENT_MODE_IMMEDIATE_KHR))
        {
            Mode = VK_PRESENT_MODE_IMMEDIATE_KHR;
        }
    }

    uint32 ImageCount = Capabilities.minImageCount + 1;
    if (Capabilities.maxImageCount > 0)
    {
        ImageCount = FMath::Min(ImageCount, Capabilities.maxImageCount);
    }

    vkDeviceWaitIdle(Device.GetDevice());
    const VkSwapchainKHR Old = Swapchain;
    const VkSwapchainCreateInfoKHR Info{
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = Surface,
        .minImageCount = ImageCount,
        .imageFormat = Format.format,
        .imageColorSpace = Format.colorSpace,
        .imageExtent = NewExtent,
        .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform = Capabilities.currentTransform,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = Mode,
        .clipped = VK_TRUE,
        .oldSwapchain = Old,
    };
    Swapchain = VK_NULL_HANDLE;
    const VkResult Result = vkCreateSwapchainKHR(Device.GetDevice(), &Info, nullptr, &Swapchain);
    if (Old != VK_NULL_HANDLE)
    {
        vkDestroySwapchainKHR(Device.GetDevice(), Old, nullptr);
    }
    DestroySemaphores();
    Images.Clear();
    if (Result != VK_SUCCESS)
    {
        Swapchain = VK_NULL_HANDLE;
        FLog::Error(LogVulkan, "Cannot create the window's images: Vulkan error {}.", static_cast<int32>(Result));
        return false;
    }

    uint32 Count = 0;
    vkGetSwapchainImagesKHR(Device.GetDevice(), Swapchain, &Count, nullptr);
    Images.SetNum(static_cast<int32>(Count));
    vkGetSwapchainImagesKHR(Device.GetDevice(), Swapchain, &Count, Images.GetData());
    const VkSemaphoreCreateInfo SemaphoreInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    for (uint32 Index = 0; Index < Count; ++Index)
    {
        VkSemaphore Semaphore = VK_NULL_HANDLE;
        vkCreateSemaphore(Device.GetDevice(), &SemaphoreInfo, nullptr, &Semaphore);
        DoneSemaphores.Add(Semaphore);
    }
    Extent = NewExtent;
    bStale = false;
    return true;
}

void MVulkanSwapchain::DestroySemaphores()
{
    for (const VkSemaphore Semaphore : DoneSemaphores)
    {
        vkDestroySemaphore(Device.GetDevice(), Semaphore, nullptr);
    }
    DoneSemaphores.Clear();
}
