#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// Smooth edges for the scene's light: each frame is drawn a part of a pixel aside and blended into the ones before
class LVulkanAntiAliasingLibrary final
{
public: // Functions
    LVulkanAntiAliasingLibrary() = delete;

    /** Decides whether the view is smoothed this frame, and where in its pixels it is drawn */
    static void Plan(FVulkanScenePass& Pass, const MInstanceScene& Instances);

    /** Gives the view's shaders what they compare this frame with, then keeps this frame for the next */
    static void WriteConstants(FVulkanScenePass& Pass, struct FSceneConstants& Constants);

    /** Records the blend of this frame's light into the view's picture, which later passes read */
    static void Record(FVulkanScenePass& Pass);

    /** True for a mode that shows what the smoothing did to each pixel, and not the picture */
    [[nodiscard]] static bool ShowsSmoothing(ESceneViewMode Mode);

    /** What the images of the view need before meshes are drawn that write how far they moved */
    static void AddAccesses(const FVulkanScenePass& Pass, TArrayView<struct FGpuAccess> Accesses, int32& Count);

private:
    /** True for a view whose edges are smoothed: one with perspective that shows its light */
    [[nodiscard]] static bool IsSmoothed(const struct FDrawScene& Scene);

    /** Makes the images it needs, when they are not there or not of the view's size; true for a new history */
    [[nodiscard]] static bool ReserveImages(FVulkanScenePass& Pass);
};
