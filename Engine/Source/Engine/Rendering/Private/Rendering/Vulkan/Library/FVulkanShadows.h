#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// The sun's cascaded shadow maps, as tiles of one shared map
class FVulkanShadows final
{
public: // Functions
    FVulkanShadows() = delete;

    /** Picks the view's cascades this frame and which regions redraw */
    [[nodiscard]] static FVulkanShadowFrame Plan(FVulkanScenePass& Pass, const class MInstanceScene& Instances,
        TUniquePtr<struct FVulkanImage>& ShadowMap);

    /** Writes the cascades of Shadows as the mesh shader reads them */
    static void WriteCascades(const FVulkanShadowFrame& Shadows, struct FSceneConstants& OutConstants);

    /** Records the cascades of Shadows; runs after culling */
    static void Record(
        FVulkanScenePass& Pass, const class MInstanceScene& Instances, const FVulkanShadowFrame& Shadows);

    /** Adds to OutShapes the lines of each slice that perspective cascades cull their casters by */
    static void AddCascadeVolumes(
        FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, TArray<struct FDrawShape>& OutShapes);

private:
    /** Decides whether the view keeps its farthest cascade's still casters this frame */
    static bool KeepFarCascade(FVulkanScenePass& Pass, const FShadowCascade& Key, int32 Resolution);

    /** Makes ShadowMap hold four tiles of at least Resolution texels across */
    static void ReserveShadowMap(
        class MVulkanDevice& Device, TUniquePtr<struct FVulkanImage>& ShadowMap, int32 Resolution);

    /** Records Cascades into Map's tiles from FirstTile on; Area is cleared first unless bKeep */
    static void RecordCascades(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows,
        TArrayView<const FShadowCascade> Cascades, int32 FirstZone, int32 FirstTile, int32 FirstView,
        struct FVulkanImage& Map, VkRect2D Area, bool bKeep);

    /** Copies the kept map into the kept cascade's tile, then draws the moving casters over it */
    static void RecordKeptCascade(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, int32 MovingView);

    /** Where tile Tile of a shadow map of tiles TileSide texels across begins */
    [[nodiscard]] static VkOffset2D GetTileOrigin(int32 Tile, int32 TileSide);
};
