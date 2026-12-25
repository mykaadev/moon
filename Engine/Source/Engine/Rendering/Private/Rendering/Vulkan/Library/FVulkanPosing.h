#pragma once

#include "CoreMinimal.h"
#include "Rendering/MInstanceScene.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// Moves the corners of the meshes that follow a pose, on the GPU
class FVulkanPosing final
{
public: // Functions
    FVulkanPosing() = delete;

    /** Moves the corners of the meshes of Instances whose pose changed, before anything of the frame reads them */
    static void Record(VkCommandBuffer Commands, class MVulkanFrames& Frames, class MVulkanDevice& Device,
        const class MVulkanAssetStore& Meshes, const class MVulkanScenePipelines& Pipelines, const MInstanceScene& Instances,
        FVulkanGpuScene& Gpu, uint64 Frame);

private: // Functions
    /** Puts the bones, or the corners, of each of Posed in Gpu's buffer for Frame; returns where each one's start, in numbers */
    [[nodiscard]] static TArray<int32> WriteBones(class MVulkanDevice& Device,
        TArrayView<const MInstanceScene::FPosedMesh> Posed, FVulkanGpuScene& Gpu, uint64 Frame);

    /** Makes the corners of every mesh page ready for Use */
    static void UseCorners(VkCommandBuffer Commands, const class MVulkanAssetStore& Meshes, uint64 Frame, EGpuUse Use);

private: // Variables
    /** How many corners one group of the shader moves */
    static constexpr uint32 CornersPerGroup = 64;

    /** How many numbers a bone has: three rows of four */
    static constexpr int32 NumbersPerBone = 12;

    /** How many numbers a corner has that no bone moves: a position, a normal and a tangent */
    static constexpr int32 NumbersPerCorner = 9;
};
