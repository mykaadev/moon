#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// The sky of a view that has one: tables worked out on the GPU, its light and its picture
class LVulkanSkyLibrary final
{
public: // Functions
    LVulkanSkyLibrary() = delete;

    /** True when Scene has a sky that its view shows the light of */
    [[nodiscard]] static bool IsLit(const struct FDrawScene& Scene);

    /** True when Scene's sky is seen behind it; false in a view without perspective */
    [[nodiscard]] static bool IsDrawn(const struct FDrawScene& Scene);

    /** Records the view's tables of the sky; makes their images the first time */
    static void RecordTables(FVulkanScenePass& Pass);

    /** Writes the light of the sun and sky, seen through the air, into the scene's constants */
    static void RecordLight(FVulkanScenePass& Pass);

    /** Draws the sky where the scene has no surface; nothing when it is not seen */
    static void Draw(FVulkanScenePass& Pass);

    /** True when a view of Scene shows the air in front of its surfaces */
    [[nodiscard]] static bool ShowsAir(const struct FDrawScene& Scene);

    /** How high the eye is above the ground, in kilometers, at least the least height the shaders take */
    [[nodiscard]] static float GetHeight(const FRenderSky& Sky);

    /** Toward the sun of Sky, of length 1 */
    [[nodiscard]] static FVector GetSunDirection(const FRenderSky& Sky);

    /** Makes the images of the tables before they are recorded */
    static void ReserveTables(class MVulkanDevice& Device, FVulkanViewState& State);

private: // Functions
    /** Records the table Target, then readies it to be read */
    static void RecordTable(FVulkanScenePass& Pass, struct FVulkanImage& Target, EScenePipeline Pipeline,
        const struct FSkyTableConstants& Constants);

    /** True when Left and Right have the same air and ground, so the same tables */
    [[nodiscard]] static bool HasSameAir(const FRenderSky& Left, const FRenderSky& Right);
};
