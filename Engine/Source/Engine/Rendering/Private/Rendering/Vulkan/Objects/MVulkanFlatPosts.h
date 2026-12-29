#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Objects/MVulkanViewPictures.h"

// Runs post processes over what a pass drew into a part of its target, such as the sprites of a 2D scene
class MVulkanFlatPosts final
{
public: // Functions
    /** What runs them on InDevice */
    explicit MVulkanFlatPosts(MVulkanDevice& InDevice);

    MVulkanFlatPosts(const MVulkanFlatPosts&) = delete;
    MVulkanFlatPosts& operator=(const MVulkanFlatPosts&) = delete;

    /** Runs Over on Target, outside of any rendering, with pictures kept under Key from frame to frame */
    void Record(VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawOver& Over, FVulkanImage& Target, uint64 Key, uint64 Frame);

    /** Releases the pictures that no view needed since the frame before Frame */
    void ReleaseUnused(uint64 Frame);

private: // Variables
    /** Two pictures for each view, which take turns: each post process reads the one and draws the other */
    MVulkanViewPictures First;
    MVulkanViewPictures Second;
};
