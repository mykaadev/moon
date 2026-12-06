#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// The sun's cascaded shadow maps. Every cascade is a tile of one shared map, two across and two
// down, that every view draws into in turn. The farthest cascade's still casters are kept in a map
// of the view's own over frames, drawn again only where casters changed, and copied into the
// shared map each frame under the moving casters
//
//     const FVulkanShadowFrame Shadows = FVulkanShadows::Plan(Pass, Instances, ShadowMap);
//     FVulkanShadows::WriteCascades(Shadows, Constants);
//     // ... culling of the shadow views ...
//     FVulkanShadows::Record(Pass, Instances, Shadows);
class FVulkanShadows final
{
public: // Functions
    FVulkanShadows() = delete;

    /** Picks the view's cascades this frame, whether its farthest one is kept and which of its regions are drawn again; makes ShadowMap large enough for them,
     *  and marks the kept map as drawn for Instances' changes so far */
    [[nodiscard]] static FVulkanShadowFrame Plan(const FVulkanScenePass& Pass, const class MInstanceScene& Instances, TUniquePtr<struct FVulkanImage>& ShadowMap);

    /** Writes the cascades of Shadows as the mesh shader reads them */
    static void WriteCascades(const FVulkanShadowFrame& Shadows, struct FSceneConstants& OutConstants);

    /** Records the cascades of Shadows: those drawn each frame into the shared map, the kept map where it is drawn again, then the kept map copied into its tile
     *  under the moving casters. Culling must have written the shadow views' draws */
    static void Record(const FVulkanScenePass& Pass, const class MInstanceScene& Instances, const FVulkanShadowFrame& Shadows);

    /** Adds to OutShapes the lines of each slice of the view that the cascades drawn with perspective cull their casters by, swept toward the sun */
    static void AddCascadeVolumes(const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, TArray<struct FDrawShape>& OutShapes);

private:
    /** Decides whether the view keeps its farthest cascade's still casters this frame, and makes or releases the map that keeps them; gives the decision */
    static bool KeepFarCascade(const FVulkanScenePass& Pass, const FShadowCascade& Key, int32 Resolution);

    /** Makes ShadowMap hold four tiles of at least Resolution texels across */
    static void ReserveShadowMap(class MVulkanDevice& Device, TUniquePtr<struct FVulkanImage>& ShadowMap, int32 Resolution);

    /** Records Cascades into Map within Area, each into its tile from FirstTile on: their casters culled as views FirstView onward, timed as cascades FirstZone onward.
     *  Area is cleared first, unless bKeep draws over what it holds */
    static void RecordCascades(const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, TArrayView<const FShadowCascade> Cascades, int32 FirstZone, int32 FirstTile, int32 FirstView, struct FVulkanImage& Map, VkRect2D Area, bool bKeep);

    /** Copies the view's kept map into the shared map's tile of the kept cascade, then draws over it the moving casters culled as view MovingView, unless that is IndexNone */
    static void RecordKeptCascade(const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, int32 MovingView);

    /** Where tile Tile of a shadow map cut into tiles TileSide texels across, two across and then down, begins */
    [[nodiscard]] static VkOffset2D GetTileOrigin(int32 Tile, int32 TileSide);
};
