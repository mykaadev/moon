#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// The stars, the Milky Way and the moon of a view's sky. The stars and the picture of the Milky Way are made once and
// shared by every view; the sky's own shader draws the Milky Way and the moon
//
//     FVulkanNight::WriteConstants(Pass, Constants); // with the rest of the scene's constants
//     FVulkanNight::RecordMilkyWay(Pass);
//     // ... inside the scene's rendering, right after the sky ...
//     FVulkanNight::DrawStars(Pass);
class FVulkanNight final
{
public: // Functions
    FVulkanNight() = delete;

    /** Writes the sun, the stars and the moon of the view's sky into Constants; makes what the stars need the first time */
    static void WriteConstants(FVulkanScenePass& Pass, struct FSceneConstants& Constants);

    /** Draws the picture of the Milky Way, the first time a view has stars */
    static void RecordMilkyWay(FVulkanScenePass& Pass);

    /** Adds the stars to the sky. Recorded inside the scene's rendering; nothing without stars or a sky that is seen */
    static void DrawStars(FVulkanScenePass& Pass);

private: // Functions
    /** True when the view's sky has stars or a Milky Way and is seen */
    [[nodiscard]] static bool HasStars(const FVulkanScenePass& Pass);

    /** Makes the buffer of the stars and the image of the Milky Way; nothing when they exist */
    static void ReserveNightSky(class MVulkanDevice& Device, FVulkanNightSky& NightSky);
};
