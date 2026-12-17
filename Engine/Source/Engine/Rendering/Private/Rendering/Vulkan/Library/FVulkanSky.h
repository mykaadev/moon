#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// The sky of a view that has one: the tables it is read from, each worked out on the GPU from how air
// scatters sunlight, the light it gives the scene, and the picture behind the scene's surfaces. The tables
// of the air are made again only when the air changes; the view around the eye is made each frame
//
//     FVulkanSky::RecordTables(Pass); // after the scene's constants are written
//     FVulkanSky::RecordLight(Pass);
//     // ... inside the scene's rendering, after the last meshes ...
//     FVulkanSky::Draw(Pass);
class FVulkanSky final
{
public: // Functions
    FVulkanSky() = delete;

    /** True when Scene has a sky that its view shows the light of */
    [[nodiscard]] static bool IsLit(const struct FDrawScene& Scene);

    /** True when Scene's sky is seen behind it: not in a view without perspective, whose lines of sight are all the same */
    [[nodiscard]] static bool IsDrawn(const struct FDrawScene& Scene);

    /** Records the view's tables of the sky; makes their images the first time. Nothing without a lit sky */
    static void RecordTables(FVulkanScenePass& Pass);

    /** Writes the light of the sun and of the sky, seen through the air, into the scene's constants. Nothing without a lit sky */
    static void RecordLight(FVulkanScenePass& Pass);

    /** Draws the sky where the scene has no surface. Recorded inside the scene's rendering; nothing when it is not seen */
    static void Draw(FVulkanScenePass& Pass);

    /** True when a view of Scene shows the air in front of its surfaces: the lit scene with perspective */
    [[nodiscard]] static bool ShowsAir(const struct FDrawScene& Scene);

    /** How high the eye is above the ground, in kilometers, at least the least height the shaders take */
    [[nodiscard]] static float GetHeight(const FRenderSky& Sky);

    /** Toward the sun of Sky, of length 1 */
    [[nodiscard]] static FVector GetSunDirection(const FRenderSky& Sky);

    /** Makes the images of the tables, for what names them before they are recorded; nothing when they exist */
    static void ReserveTables(class MVulkanDevice& Device, FVulkanViewState& State);

private: // Functions
    /** Records the table Target, then readies it to be read */
    static void RecordTable(FVulkanScenePass& Pass, struct FVulkanImage& Target, EScenePipeline Pipeline,
        const struct FSkyTableConstants& Constants);

    /** True when Left and Right have the same air and ground, so the same tables, whatever their heights */
    [[nodiscard]] static bool HasSameAir(const FRenderSky& Left, const FRenderSky& Right);
};
