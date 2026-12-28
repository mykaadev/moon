#pragma once

#include "Assets/Meshes/Types/FDetailView.h"
#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

// Culling on the GPU: each view's draws keep only the instances it sees
class LVulkanCullingLibrary final
{
public: // Functions
    LVulkanCullingLibrary() = delete;

    /** Starts the view's counts at zero, in GPU memory */
    static void ResetCounts(FVulkanScenePass& Pass);

    /** Culls the camera and the shadow pages of Shadows into their draws */
    static FCullConstants Record(
        FVulkanScenePass& Pass, const class MInstanceScene& Instances, const FVulkanShadowFrame& Shadows);

    /** Culls the camera a second time against a depth pyramid of the first pass's depth */
    static void RecordSecondPass(FVulkanScenePass& Pass, const FCullConstants& Cull);

    /** Ends the view's culling in the frame: what the camera saw becomes next frame's to read */
    static void Finish(
        FVulkanScenePass& Pass, const class MInstanceScene& Instances, bool bDrew);

    /** Reports the views' culling counts to Insights; does nothing in Shipping */
    static void ReadCounts(class MVulkanDevice& Device, TArrayView<FVulkanViewSlot* const> Finished);

    /** The size of level Level of a view's depth pyramid: one texel per 2^(Level+1) pixels */
    [[nodiscard]] static VkExtent2D GetPyramidLevelSize(VkExtent2D Size, uint32 Level);

    /** Gives the level count of a depth pyramid and where each starts; returns the float total */
    static uint32 GetPyramidLevels(VkExtent2D Size, uint32& OutLevelCount, uint32 (&OutStarts)[MaxPyramidLevels]);

    /** The error that Scene's camera allows a surface near its eye, when it may stray Pixels pixels */
    [[nodiscard]] static FDetailView GetDetailView(const struct FDrawScene& Scene, float Pixels);

private: // Variables
    /** How many times farther the shadow of what sways may stray: its edges move all the time, so nobody sees them simpler */
    static constexpr float SwayDetail = 2.0f;

private: // Functions
    /** Writes the views culling sees this frame: the camera, then each level of the pages of Shadows */
    static void WriteViews(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows);

    /** The culling view of level Level of the shadow pages of Shadows, in a scene with wind when bWind is true */
    [[nodiscard]] static FCullView MakeShadowView(const FVulkanShadowFrame& Shadows, int32 Level, bool bWind);

    /** Makes the occlusion culling buffers ready, with everything seen when nothing was */
    static void PrepareOcclusion(FVulkanScenePass& Pass, const class MInstanceScene& Instances);

    /** Builds the depth pyramid from Depth, each level the farthest depth of two by two below */
    static void RecordPyramid(FVulkanScenePass& Pass, struct FVulkanImage& Depth);
};
