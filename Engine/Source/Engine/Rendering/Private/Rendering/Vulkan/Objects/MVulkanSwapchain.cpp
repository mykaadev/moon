#include "Rendering/Vulkan/Objects/MVulkanSwapchain.h"

#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

#include <SDL3/SDL_vulkan.h>

static constexpr FLogCategory LogVulkan = FLogCategory("Vulkan");

MVulkanSwapchain::MVulkanSwapchain(MVulkanDevice& InDevice, SDL_Window& InWindow, VkSurfaceKHR InSurface)
    : Device(InDevice), Window(InWindow), Surface(InSurface)
{
}

MVulkanSwapchain::~MVulkanSwapchain()
{
    DropSurface();
}

bool MVulkanSwapchain::Acquire(VkExtent2D Size, VkSemaphore Ready, uint32& OutImage)
{
    if (Size.width == 0 || Size.height == 0 || (Surface == VK_NULL_HANDLE && !MakeSurface()))
    {
        return false;
    }
    if ((bStale || Size.width != AskedSize.width || Size.height != AskedSize.height) && !Recreate(Size))
    {
        return false;
    }
    return Check(vkAcquireNextImageKHR(Device.GetDevice(), Swapchain, UINT64_MAX, Ready, VK_NULL_HANDLE, &OutImage), "take the next window image");
}

void MVulkanSwapchain::Present(uint32 Image)
{
    const VkSemaphore Done = GetDoneSemaphore(Image);
    VkPresentInfoKHR Info;
    Info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    Info.waitSemaphoreCount = 1;
    Info.pWaitSemaphores = &Done;
    Info.swapchainCount = 1;
    Info.pSwapchains = &Swapchain;
    Info.pImageIndices = &Image;
    Check(vkQueuePresentKHR(Device.GetQueue(), &Info), "show the frame");
}

bool MVulkanSwapchain::Check(VkResult Result, FStringView Doing)
{
    switch (Result)
    {
    case VK_SUCCESS:
        return true;
    case VK_SUBOPTIMAL_KHR:
        bStale = true;
        return true;
    case VK_ERROR_OUT_OF_DATE_KHR:
        bStale = true;
        return false;
    case VK_ERROR_SURFACE_LOST_KHR:
        DropSurface();
        return false;
    default:
        LLogLibrary::Warning(LogVulkan, "Cannot {}: Vulkan error {}.", Doing, static_cast<int32>(Result));
        return false;
    }
}

bool MVulkanSwapchain::MakeSurface()
{
    // Without a word when it fails: a phone's window has none for a moment
    if (!SDL_Vulkan_CreateSurface(&Window, Device.GetInstance(), nullptr, &Surface))
    {
        Surface = VK_NULL_HANDLE;
        return false;
    }
    VkBool32 bPresents = VK_FALSE;
    vkGetPhysicalDeviceSurfaceSupportKHR(Device.GetPhysicalDevice(), Device.GetQueueFamily(), Surface, &bPresents);
    if (bPresents == VK_FALSE)
    {
        DropSurface();
        return false;
    }
    LLogLibrary::Info(LogVulkan, "Made the window's surface again.");
    return true;
}

void MVulkanSwapchain::DropSurface()
{
    vkDeviceWaitIdle(Device.GetDevice());
    DestroySemaphores();
    Images.Clear();
    if (Swapchain != VK_NULL_HANDLE)
    {
        vkDestroySwapchainKHR(Device.GetDevice(), Swapchain, nullptr);
        Swapchain = VK_NULL_HANDLE;
    }
    if (Surface != VK_NULL_HANDLE)
    {
        vkDestroySurfaceKHR(Device.GetInstance(), Surface, nullptr);
        Surface = VK_NULL_HANDLE;
    }
    bStale = true;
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
    VkSurfaceCapabilitiesKHR Capabilities;
    if (!Check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(PhysicalDevice, Surface, &Capabilities), "ask what the window can show"))
    {
        return false;
    }

    // The surface may fix the size; otherwise the window's
    VkExtent2D NewExtent = Capabilities.currentExtent;
    if (NewExtent.width == UINT32_MAX)
    {
        NewExtent.width =
            LMathLibrary::Clamp(Size.width, Capabilities.minImageExtent.width, Capabilities.maxImageExtent.width);
        NewExtent.height =
            LMathLibrary::Clamp(Size.height, Capabilities.minImageExtent.height, Capabilities.maxImageExtent.height);
    }
    if (NewExtent.width == 0 || NewExtent.height == 0)
    {
        return false;
    }
    if ((Capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) == 0)
    {
        LLogLibrary::Error(LogVulkan, "The window cannot take copied images, so nothing is shown.");
        return false;
    }

    const VkSurfaceFormatKHR Format = PickFormat();
    const VkPresentModeKHR Mode = PickPresentMode();
    uint32 ImageCount = Capabilities.minImageCount + 1;
    if (Capabilities.maxImageCount > 0)
    {
        ImageCount = LMathLibrary::Min(ImageCount, Capabilities.maxImageCount);
    }

    vkDeviceWaitIdle(Device.GetDevice());
    const VkSwapchainKHR Old = Swapchain;
    VkSwapchainCreateInfoKHR Info;
    Info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    Info.surface = Surface;
    Info.minImageCount = ImageCount;
    Info.imageFormat = Format.format;
    Info.imageColorSpace = Format.colorSpace;
    Info.imageExtent = NewExtent;
    Info.imageArrayLayers = 1;
    Info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    Info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    Info.preTransform = Capabilities.currentTransform;
    Info.compositeAlpha = PickAlpha(Capabilities.supportedCompositeAlpha);
    Info.presentMode = Mode;
    Info.clipped = VK_TRUE;
    Info.oldSwapchain = Old;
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
        bStale = true;
        return Check(Result, "create the window's images");
    }

    ReadImages();
    Extent = NewExtent;
    AskedSize = Size;
    bStale = false;
    return true;
}

VkSurfaceFormatKHR MVulkanSwapchain::PickFormat() const
{
    const TArray<VkSurfaceFormatKHR> Formats = MVulkanDevice::GetList<VkSurfaceFormatKHR>(
        vkGetPhysicalDeviceSurfaceFormatsKHR, Device.GetPhysicalDevice(), Surface);
    for (const VkSurfaceFormatKHR& Candidate : Formats)
    {
        if ((Candidate.format == VK_FORMAT_B8G8R8A8_UNORM || Candidate.format == VK_FORMAT_R8G8B8A8_UNORM)
            && Candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
        {
            return Candidate;
        }
    }
    const VkSurfaceFormatKHR Fallback = VkSurfaceFormatKHR(VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR);
    return Formats.IsEmpty() ? Fallback : Formats[0];
}

VkCompositeAlphaFlagBitsKHR MVulkanSwapchain::PickAlpha(VkCompositeAlphaFlagsKHR Supported)
{
    for (const VkCompositeAlphaFlagBitsKHR Alpha : {VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR, VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR})
    {
        if ((Supported & Alpha) != 0)
        {
            return Alpha;
        }
    }
    return VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR;
}

VkPresentModeKHR MVulkanSwapchain::PickPresentMode() const
{
    if (bVSync)
    {
        return VK_PRESENT_MODE_FIFO_KHR;
    }
    const TArray<VkPresentModeKHR> Modes = MVulkanDevice::GetList<VkPresentModeKHR>(
        vkGetPhysicalDeviceSurfacePresentModesKHR, Device.GetPhysicalDevice(), Surface);
    for (const VkPresentModeKHR Mode : {VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR})
    {
        if (Modes.Contains(Mode))
        {
            return Mode;
        }
    }
    return VK_PRESENT_MODE_FIFO_KHR;
}

void MVulkanSwapchain::ReadImages()
{
    Images = MVulkanDevice::GetList<VkImage>(vkGetSwapchainImagesKHR, Device.GetDevice(), Swapchain);
    for (int32 Index = 0; Index < Images.Num(); ++Index)
    {
        DoneSemaphores.Add(Device.MakeSemaphore());
    }
}

void MVulkanSwapchain::DestroySemaphores()
{
    for (const VkSemaphore Semaphore : DoneSemaphores)
    {
        vkDestroySemaphore(Device.GetDevice(), Semaphore, nullptr);
    }
    DoneSemaphores.Clear();
}
