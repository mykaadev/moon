#pragma once

#include "Assets/Meshes/Libraries/LMeshDetailLibrary.h"
#include "Core/CoreMinimal.h"
#include "Rendering/Objects/MInstanceScene.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

// The clusters of placed meshes: culled on the GPU after the culling of whole meshes, and drawn
class LVulkanClustersLibrary final
{
public: // Functions
    LVulkanClustersLibrary() = delete;

    /** True when Batch has clusters; a run of one alone is drawn as it is */
    [[nodiscard]] static bool HasClusters(const MInstanceScene::FBatch& Batch);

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

    /** Copies out how much room each bin took, for the frame that has this slot next */
    static void CopyUsed(FVulkanScenePass& Pass);

    /** Records the draw of the clusters of the run that starts at Command, with the pipeline and the page bound */
    static void Draw(FVulkanScenePass& Pass, int32 Command);

public: // Variables
    /** How many cluster draws a view has room for at first, when its meshes could show that many */
    static constexpr uint64 FirstClusterRoom = 1024 * 1024;

    /** How many groups of clusters are culled at once at first, and at most for the camera and for shadows: rows of the most that every GPU can start side by side */
    static constexpr uint64 FirstTaskRoom = 65535 * 8;
    static constexpr uint64 MostTasks = 65535 * 64;

    /** How many clusters one group of the culling shader tests */
    static constexpr uint32 ClustersPerTask = LMeshDetailLibrary::BlockSize;

    /** A mesh that shows up to so many clusters has them tested beside those of other meshes */
    static constexpr uint32 FewClusters = 16;

    /** The most of those tested at once: 32 MB */
    static constexpr uint32 MostSingles = 4 * 1024 * 1024;

    /** The most bins whose use is read back; scenes have a few dozen */
    static constexpr int32 MostUsedBins = 4096;

private: // Functions
    /** The bins as culling left them when this slot was last drawn; empty when it had other bins than BinCount */
    [[nodiscard]] static TArray<struct FClusterBin> ReadUsed(FVulkanScenePass& Pass, int32 BinCount);

    /** Makes the room of the view as large as Wanted cluster draws, as far as the settings and the free memory of the GPU allow */
    static void GrowRoom(FVulkanScenePass& Pass, uint64 Wanted);

    /** Culls whole blocks of clusters, which adds the tasks for the clusters of the others */
    static void RecordBlocks(FVulkanScenePass& Pass, const FCullConstants& Cull);

    /** What both shaders get, from what the culling of whole meshes got */
    [[nodiscard]] static FClusterCullConstants GetConstants(const FCullConstants& Cull);

    /** True when the view shows which cluster each pixel belongs to */
    [[nodiscard]] static bool IsShown(const FVulkanScenePass& Pass);
};
