#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"

// Draws the light of 2D scenes: for each view a picture of how bright each place of the plane is, which the sprites are then drawn with
class MVulkanFlatLights final
{
public: // Functions
    /** What draws them on InDevice */
    explicit MVulkanFlatLights(MVulkanDevice& InDevice)
        : Device(InDevice)
    {
    }

    /** Releases the pictures and the buffers */
    ~MVulkanFlatLights();

    MVulkanFlatLights(const MVulkanFlatLights&) = delete;
    MVulkanFlatLights& operator=(const MVulkanFlatLights&) = delete;

    /** Copies the lights of List to where the GPU reads those of the frame in Slot */
    void Upload(int32 Slot, const struct FDrawList& List);

    /** Draws the picture of View, kept under Key from frame to frame, with the lights of the frame in Slot. Gives its place among all textures */
    [[nodiscard]] uint32 Record(VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawFlatView& View, uint64 Key, int32 Slot, uint64 Frame);

    /** Releases the pictures that no view needed since the frame before Frame */
    void ReleaseUnused(uint64 Frame);

private: // Types
    /** The picture of one view */
    struct FPicture final
    {
        /** The view */
        uint64 Key = 0;

        /** Its light, half as large as the view each way */
        TUniquePtr<FVulkanImage> Image;

        /** The last frame that drew it */
        uint64 Frame = 0;
    };

private: // Variables
    /** The device */
    MVulkanDevice& Device;

    /** The lights and their distances, by frame in flight */
    TUniquePtr<FVulkanBuffer> Lights[FramesInFlight];
    TUniquePtr<FVulkanBuffer> Distances[FramesInFlight];

    /** The picture of each view */
    TArray<FPicture> Pictures;
};
