#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"

// Draws grids of tiles: one draw for each, with a quad for each of its chunks in view
class MVulkanTiles final
{
public: // Functions
    /** What draws them on InDevice */
    explicit MVulkanTiles(MVulkanDevice& InDevice);

    /** Releases the buffers */
    ~MVulkanTiles();

    MVulkanTiles(const MVulkanTiles&) = delete;
    MVulkanTiles& operator=(const MVulkanTiles&) = delete;

    /** Copies the chunks of List to where the GPU reads those of the frame in Slot */
    void Upload(int32 Slot, const struct FDrawList& List);

    /** Draws the grid numbered Index of List, whose chunks are in Slot, with the light and fog that Shade says. Its pipeline is bound */
    void Record(VkCommandBuffer Commands, class MVulkanFrames& Frames, const FDrawList& List, int32 Index, const struct FFlatShade& Shade, int32 Slot) const;

private: // Variables
    /** The device */
    MVulkanDevice& Device;

    /** The chunks and their cells, by frame in flight */
    TUniquePtr<FVulkanBuffer> Chunks[FramesInFlight];
    TUniquePtr<FVulkanBuffer> Cells[FramesInFlight];
};
