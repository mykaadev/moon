#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

// The sun's shadows: a map in small pages, as sharp as the screen needs, kept over frames and drawn where they changed
class LVulkanShadowsLibrary final
{
public: // Functions
    LVulkanShadowsLibrary() = delete;

    /** Decides what the view's shadow pages need this frame, and writes it for the shaders */
    [[nodiscard]] static FVulkanShadowFrame Plan(FVulkanScenePass& Pass, const class MInstanceScene& Instances);

    /** How wide the texels of Scene's shadow map come out at most, by the distance from the eye */
    [[nodiscard]] static struct FDetailView GetTexelView(const struct FDrawScene& Scene);

    /** How many of its texels a caster may stray in Scene */
    [[nodiscard]] static float GetCasterTexels(const FDrawScene& Scene);

    /** Picks the pages drawn this frame on the GPU, from what the camera saw last frame; runs before culling */
    static void RecordPages(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows);

    /** Adds what culling reads and writes for shadows to Accesses, after the Count that it holds */
    static void AddCullAccesses(const FVulkanScenePass& Pass, TArrayView<FGpuAccess> Accesses, int32& Count);

    /** Finds the groups of casters that touch a page drawn, a dispatch that the GPU sizes; its pipeline takes Constants */
    static void CullGroups(FVulkanScenePass& Pass, const FGroupCullConstants& Constants);

    /** Draws the pages picked this frame; runs after culling */
    static void Record(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows);

    /** Adds what reading the shadows takes to Accesses, after the Count that it holds */
    static void AddReadAccesses(const FVulkanScenePass& Pass, TArrayView<FGpuAccess> Accesses, int32& Count);

    /** Marks the pages that the finished picture shows, for the next frame */
    static void Mark(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, bool bMore);

private: // Types
    /** Where the parts of the pages' memory start, in bytes */
    struct FLayout final
    {
        /** Whether the camera sees a page; emptied before each marking */
        uint64 Marks = 0;

        /** What outlives the frame */
        uint64 Table = 0;
        uint64 Pages = 0;
        uint64 State = 0;

        /** What each frame starts empty */
        uint64 Rows = 0;
        uint64 ChangedRows = 0;
        uint64 SwayingRows = 0;
        uint64 WaitingRows = 0;
        uint64 Counts = 0;
        uint64 Blocks = 0;

        /** Lists */
        uint64 Asking = 0;
        uint64 Offered = 0;
        uint64 Drawn = 0;
        uint64 End = 0;
    };

private: // Functions
    /** The layout of the memory of PageCount pages in LevelCount levels */
    [[nodiscard]] static FLayout GetLayout(int32 LevelCount, int32 PageCount);

    /** The direction of the sunlight this frame: in steps while it is steady, so that pages are kept */
    [[nodiscard]] static FVector UpdateSun(FVulkanScenePass& Pass);

    /** Makes the pool and the memory of the pages ready; true when something of it is new */
    [[nodiscard]] static bool Reserve(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows);

    /** Releases the pool and the memory once no shadows were drawn for a while */
    static void ReleaseUnused(FVulkanScenePass& Pass);

    /** Writes the layout of the map around the eye, now by Now and last frame by Last */
    static void WritePages(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, const FVulkanShadowKey& Now,
        const FVulkanShadowKey& Last);

    /** Empties the parts of the memory that this frame starts without */
    static void Forget(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows);

    /** Fills Bytes of the pages' memory from Start on with zeros */
    static void Empty(FVulkanScenePass& Pass, uint64 Start, uint64 End);
};
