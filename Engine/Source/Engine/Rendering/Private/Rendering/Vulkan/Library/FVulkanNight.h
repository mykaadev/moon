#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// The stars, Milky Way and moon of a view's sky; the first two are shared by every view
class FVulkanNight final
{
public: // Functions
    FVulkanNight() = delete;

    /** Writes the sun, stars and moon of the view's sky into Constants */
    static void WriteConstants(FVulkanScenePass& Pass, struct FSceneConstants& Constants);

    /** Draws the picture of the Milky Way, the first time a view has stars */
    static void RecordMilkyWay(FVulkanScenePass& Pass);

    /** Adds the stars to the sky, inside the scene's rendering */
    static void DrawStars(FVulkanScenePass& Pass);

private: // Functions
    /** True when the view's sky has stars or a Milky Way and is seen */
    [[nodiscard]] static bool HasStars(const FVulkanScenePass& Pass);

    /** Makes the buffer of the stars and the image of the Milky Way; nothing when they exist */
    static void ReserveNightSky(class MVulkanDevice& Device, FVulkanNightSky& NightSky);
};
