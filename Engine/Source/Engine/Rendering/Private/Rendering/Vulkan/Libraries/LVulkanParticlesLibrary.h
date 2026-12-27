#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// Draws the particles of effects over the scene
class LVulkanParticlesLibrary final
{
public: // Functions
    LVulkanParticlesLibrary() = delete;

    /** True when Scene has particles and shows them: the views that show how the scene is drawn do not */
    [[nodiscard]] static bool IsDrawn(const struct FDrawScene& Scene);

    /** Draws them over the light of Pass once its edges are smoothed, so that fast ones leave no trail in the smoothing */
    static void Record(FVulkanScenePass& Pass);

private:
    /** Copies the smoothed light back to the scene's own image, as the next frame needs it without particles */
    static void TakeSmoothed(FVulkanScenePass& Pass);
};
