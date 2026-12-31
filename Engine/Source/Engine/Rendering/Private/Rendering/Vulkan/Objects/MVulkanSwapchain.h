#pragma once

#include "Core/CoreMinimal.h"

#include <volk.h>

// The surface of the window and the images that it shows in turn. The frame is copied into one, which is then shown. A phone takes the surface
// away while the program is in the background, so it can go at any call, and the next image makes it again
class MVulkanSwapchain final
{
public: // Functions
    /** Constructor. It owns InSurface, the surface of InWindow */
    MVulkanSwapchain(class MVulkanDevice& InDevice, struct SDL_Window& InWindow, VkSurfaceKHR InSurface);

    /** Waits for the GPU, then releases the images and the surface */
    ~MVulkanSwapchain();

    MVulkanSwapchain(const MVulkanSwapchain&) = delete;
    MVulkanSwapchain& operator=(const MVulkanSwapchain&) = delete;

    /** Takes the next image to show, Size pixels large; false when nothing can be shown now */
    [[nodiscard]] bool Acquire(VkExtent2D Size, VkSemaphore Ready, uint32& OutImage);

    /** Shows the image Image once its drawing is done */
    void Present(uint32 Image);

    /** Waits for the GPU, then releases the images and the surface; the next Acquire makes them again */
    void DropSurface();

    /** Turns waiting for the display on or off, from the next image on */
    void SetVSync(bool bEnabled);

    /** The image Image */
    [[nodiscard]] VkImage GetImage(uint32 Image) const { return Images[static_cast<int32>(Image)]; }

    /** Signaled when the drawing of the image Image is done */
    [[nodiscard]] VkSemaphore GetDoneSemaphore(uint32 Image) const { return DoneSemaphores[static_cast<int32>(Image)]; }

    /** The size of the images */
    [[nodiscard]] VkExtent2D GetExtent() const { return Extent; }

private:
    /** Makes the window's surface; false while it has none */
    bool MakeSurface();

    /** Looks at what Vulkan said about the surface: makes the images or the surface again if it asks for that. False when Doing failed */
    bool Check(VkResult Result, FStringView Doing);

    /** Makes the images again, Size pixels large */
    bool Recreate(VkExtent2D Size);

    /** The surface's format for 8-bit color without conversion */
    [[nodiscard]] VkSurfaceFormatKHR PickFormat() const;

    /** How the window goes with what is behind it: without showing it, where the surface can */
    [[nodiscard]] static VkCompositeAlphaFlagBitsKHR PickAlpha(VkCompositeAlphaFlagsKHR Supported);

    /** Waiting for the display, else the fastest mode that never tears */
    [[nodiscard]] VkPresentModeKHR PickPresentMode() const;

    /** Reads the new swapchain's images and makes a semaphore for each */
    void ReadImages();

    /** Releases the semaphores */
    void DestroySemaphores();

private: // Variables
    /** The device */
    class MVulkanDevice& Device;

    /** The window */
    struct SDL_Window& Window;

    /** Its surface; null while it has none */
    VkSurfaceKHR Surface = VK_NULL_HANDLE;

    /** The swapchain, or null before the first image */
    VkSwapchainKHR Swapchain = VK_NULL_HANDLE;

    /** Its images */
    TArray<VkImage> Images;

    /** One per image: signaled when its drawing is done */
    TArray<VkSemaphore> DoneSemaphores;

    /** The size of the images */
    VkExtent2D Extent = VkExtent2D();

    /** The size that was asked for when they were made, which the surface may not follow */
    VkExtent2D AskedSize = VkExtent2D();

    /** True while waiting for the display */
    bool bVSync = true;

    /** True when the images must be made again before the next one is taken */
    bool bStale = true;
};
