#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

// Culling on the GPU: each view's draws keep only the instances it sees. With occlusion culling the
// camera culls twice: first what it saw last frame, then, against a depth pyramid of what that
// drew, everything else in its view
//
//     const FCullConstants Cull = FVulkanCulling::Record(Pass, Instances, Shadows, bTwoPasses, SecondView);
//     // ... the first mesh pass ...
//     FVulkanCulling::RecordSecondPass(Pass, Cull);
//     // ... the second mesh pass ...
//     FVulkanCulling::Finish(Pass, Instances, bTwoPasses, true);
class FVulkanCulling final
{
public: // Functions
    FVulkanCulling() = delete;

    /** Culls the camera and each shadow view of Shadows into their draws; with bTwoPasses as occlusion culling's first
     *  pass, which leaves view SecondView for the second. Gives the constants the second pass starts from */
    static FCullConstants Record(const FVulkanScenePass& Pass, const class MInstanceScene& Instances,
        const FVulkanShadowFrame& Shadows, bool bTwoPasses, int32 SecondView);

    /** Culls the camera a second time, into its second set of draws: everything in its view against a depth pyramid of
     *  the first pass's depth. Writes what it saw for next frame */
    static void RecordSecondPass(const FVulkanScenePass& Pass, const FCullConstants& Cull);

    /** Ends the view's culling in the frame: what the camera saw becomes next frame's to read, and when it drew, the
     *  counts are copied out for the CPU */
    static void Finish(
        const FVulkanScenePass& Pass, const class MInstanceScene& Instances, bool bTwoPasses, bool bDrew);

    /** Reads the counts of every view in Views from the frame in flight Slot, which has finished, and reports their
     *  sums to Insights. Does nothing in Shipping */
    static void ReadCounts(class MVulkanDevice& Device, TMap<uint64, FVulkanViewState>& Views, int32 Slot);

    /** The size of level Level of the depth pyramid of a view Size pixels large: one texel for each block of
     *  2^(Level+1) pixels across and down */
    [[nodiscard]] static VkExtent2D GetPyramidLevelSize(VkExtent2D Size, uint32 Level);

    /** How many levels the depth pyramid of a view Size pixels large has, down to one texel, and where each starts, in
     *  floats; gives how many floats it holds */
    static uint32 GetPyramidLevels(VkExtent2D Size, uint32& OutLevelCount, uint32 (&OutStarts)[MaxPyramidLevels]);

private:
    /** Writes the views culling sees this frame: the camera, then each shadow view of Shadows */
    static void WriteViews(const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows);

    /** The culling view of the shadow view ShadowView of Shadows, made from the camera's view Camera */
    [[nodiscard]] static FCullView MakeShadowView(
        const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, const FCullView& Camera, int32 ShadowView);

    /** Makes the buffers of occlusion culling ready: what the camera saw last frame, everything when nothing was, and
     *  where the second pass reads */
    static void PrepareOcclusion(const FVulkanScenePass& Pass, const class MInstanceScene& Instances);

    /** Builds the view's depth pyramid from the depth image Depth: each level the farthest depth of two by two of the
     *  one below */
    static void RecordPyramid(const FVulkanScenePass& Pass, struct FVulkanImage& Depth);

    /** Copies the planes From into the first planes of To */
    static void CopyPlanes(const float (&From)[6][4], float (&To)[12][4]);
};
