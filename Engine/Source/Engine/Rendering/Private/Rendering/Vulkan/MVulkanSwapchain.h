#pragma once

#include "CoreMinimal.h"

#include <volk.h>

// The images that the window shows in turn. The frame is copied into one, which is then shown
class MVulkanSwapchain final
{
public: // Functions
    /** Constructor */
    explicit MVulkanSwapchain(class MVulkanDevice& InDevice);

    /** Waits for the GPU, then releases the images */
    ~MVulkanSwapchain();

    MVulkanSwapchain(const MVulkanSwapchain&) = delete;
    MVulkanSwapchain& operator=(const MVulkanSwapchain&) = delete;

    /** Takes the next image to show, Size pixels large; Ready is signaled once it can be written. False when nothing
     *  can be shown now, as while minimized */
    [[nodiscard]] bool Acquire(VkExtent2D Size, VkSemaphore Ready, uint32& OutImage);

    /** Shows the image Image once its drawing is done */
    void Present(uint32 Image);

    /** Turns waiting for the display on or off, from the next image on */
    void SetVSync(bool bEnabled);

    /** The image Image */
    [[nodiscard]] VkImage GetImage(uint32 Image) const { return Images[static_cast<int32>(Image)]; }

    /** Signaled when the drawing of the image Image is done */
    [[nodiscard]] VkSemaphore GetDoneSemaphore(uint32 Image) const { return DoneSemaphores[static_cast<int32>(Image)]; }

    /** The size of the images */
    [[nodiscard]] VkExtent2D GetExtent() const { return Extent; }

private:
    /** Makes the images again, Size pixels large */
    bool Recreate(VkExtent2D Size);

    /** The surface's format for 8-bit color without conversion, as every texture and color in the engine is */
    [[nodiscard]] VkSurfaceFormatKHR PickFormat() const;

    /** Waiting for the display shows every frame whole; without it, the fastest mode that never tears, then any */
    [[nodiscard]] VkPresentModeKHR PickPresentMode() const;

    /** Reads the new swapchain's images and makes a semaphore for each */
    void ReadImages();

    /** Releases the semaphores */
    void DestroySemaphores();

private: // Variables
    /** The device */
    class MVulkanDevice& Device;

    /** The swapchain, or null before the first image */
    VkSwapchainKHR Swapchain = VK_NULL_HANDLE;

    /** Its images */
    TArray<VkImage> Images;

    /** One per image: signaled when its drawing is done */
    TArray<VkSemaphore> DoneSemaphores;

    /** The size of the images */
    VkExtent2D Extent = VkExtent2D();

    /** True while waiting for the display */
    bool bVSync = true;

    /** True when the images must be made again before the next one is taken */
    bool bStale = true;
};
