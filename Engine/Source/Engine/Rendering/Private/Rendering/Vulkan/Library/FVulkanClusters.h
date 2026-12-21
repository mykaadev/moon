#pragma once

#include "CoreMinimal.h"
#include "Meshes/Library/FMeshDetail.h"
#include "Rendering/MInstanceScene.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

// The clusters of placed meshes: culled on the GPU after the culling of whole meshes, and drawn
class FVulkanClusters final
{
public: // Functions
    FVulkanClusters() = delete;

    /** True when the sections of Batch are drawn in clusters in Pass */
    [[nodiscard]] static bool HasClusters(const FVulkanScenePass& Pass, const MInstanceScene::FBatch& Batch);

    /** Gives each run of Draws with clusters a bin in Pass's plan; bSecondCamera when the last view is the camera's */
    static void Plan(FVulkanScenePass& Pass, TArrayView<const MInstanceScene::FBatch> Batches, int32 ViewCount,
        bool bSecondCamera, TArray<FDrawCommand>& Draws);

    /** Makes the frame's buffers ready; gives where FClusterWork is, or zero without clusters */
    [[nodiscard]] static VkDeviceAddress Prepare(FVulkanScenePass& Pass);

    /** Makes the camera's answers of last frame ready to read, all seen when bForget, and this frame's empty */
    static void PrepareSeen(FVulkanScenePass& Pass, const MInstanceScene& Instances, bool bForget);

    /** Empties the list of tasks before the culling of whole meshes fills it */
    static void ResetTasks(FVulkanScenePass& Pass);

    /** Culls the clusters of the meshes that the culling pass of Cull let through */
    static void Record(FVulkanScenePass& Pass, const FCullConstants& Cull);

    /** Adds what drawing the clusters reads to Accesses, after the Count that it holds */
    static void AddAccesses(const FVulkanScenePass& Pass, TArrayView<FGpuAccess> Accesses, int32& Count);

    /** Records the draw of the clusters of the run that starts at Command, with the pipeline and the page bound */
    static void Draw(FVulkanScenePass& Pass, int32 Command);

public: // Variables
    /** The most groups of clusters culled at once: 8 rows of the most that every GPU can start side by side */
    static constexpr uint32 MostTasks = 65535 * 8;

    /** How many clusters one group of the culling shader tests */
    static constexpr uint32 ClustersPerTask = FMeshDetail::BlockSize;

    /** A mesh that shows up to so many clusters has them tested beside those of other meshes */
    static constexpr uint32 FewClusters = 16;

    /** The most of those tested at once: 32 MB */
    static constexpr uint32 MostSingles = 4 * 1024 * 1024;

private: // Functions
    /** Culls whole blocks of clusters, which adds the tasks for the clusters of the others */
    static void RecordBlocks(FVulkanScenePass& Pass, const FCullConstants& Cull);

    /** What both shaders get, from what the culling of whole meshes got */
    [[nodiscard]] static FClusterCullConstants GetConstants(const FCullConstants& Cull);

    /** True when the view shows which cluster each pixel belongs to */
    [[nodiscard]] static bool IsShown(const FVulkanScenePass& Pass);
};
