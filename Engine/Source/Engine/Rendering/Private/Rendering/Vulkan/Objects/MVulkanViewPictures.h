#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

// Pictures of the same kind that views draw into, each kept from frame to frame while its view shows
class MVulkanViewPictures final
{
public: // Functions
    /** Pictures of InFormat on InDevice, with InMoreUsage beside being drawn into and read; Label must be a string literal */
    MVulkanViewPictures(MVulkanDevice& InDevice, VkFormat InFormat, const char* InLabel, VkImageUsageFlags InMoreUsage = 0)
        : Device(InDevice), Format(InFormat), Label(InLabel), MoreUsage(InMoreUsage)
    {
    }

    /** Releases them once the GPU is done */
    ~MVulkanViewPictures();

    MVulkanViewPictures(const MVulkanViewPictures&) = delete;
    MVulkanViewPictures& operator=(const MVulkanViewPictures&) = delete;

    /** The picture that Key names, as large as Size, for the frame Frame. It holds what it held, or nothing when it is new */
    [[nodiscard]] FVulkanImage& Take(uint64 Key, VkExtent2D Size, uint64 Frame);

    /** Releases the pictures that no view took since the frame before Frame */
    void ReleaseUnused(uint64 Frame);

private: // Types
    /** The picture of one view */
    struct FPicture final
    {
        /** What names it */
        uint64 Key = 0;

        /** The picture */
        TUniquePtr<FVulkanImage> Image;

        /** The last frame that took it */
        uint64 Frame = 0;
    };

private: // Variables
    /** The device */
    MVulkanDevice& Device;

    /** What they are like */
    VkFormat Format;
    const char* Label;
    VkImageUsageFlags MoreUsage;

    /** The pictures */
    TArray<TUniquePtr<FPicture>> Pictures;
};
