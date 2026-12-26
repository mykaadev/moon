#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// Lines, points and billboards over a 3D scene, depth-tested first and those on top last
class LVulkanShapesLibrary final
{
public: // Functions
    LVulkanShapesLibrary() = delete;

    /** Writes Shapes where the view's drawing in the frame slot InFlight reads them */
    static void Upload(
        class MVulkanDevice& Device, FVulkanViewSlot& InFlight, TArrayView<const struct FDrawShape> Shapes);

    /** Copies Shapes into Out, depth-testing ones first; gives how many test depth */
    static uint32 Write(TArrayView<const struct FDrawShape> Shapes, struct FDrawShape* Out);

    /** Records Count of the view's shapes from First on, over the scene, tested against its depth */
    static void Draw(FVulkanScenePass& Pass, uint32 First, uint32 Count);
};
