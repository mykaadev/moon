#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// Draws the wind over the ground of a 3D scene, for the overlays that show it
class LVulkanWindViewLibrary final
{
public: // Functions
    LVulkanWindViewLibrary() = delete;

    /** Records what the scene asks for over what is drawn; nothing without a wind */
    static void Draw(FVulkanScenePass& Pass);

private: // Variables
    /** The bits of FWindViewConstants::Shown, as WindView.slang has them */
    static constexpr uint32 ShowArrows = 1;
    static constexpr uint32 ShowGusts = 2;
    static constexpr uint32 ShowPushes = 4;

    /** How many cells can have an arrow: 64 by 64 in each of five sizes for the wind, and as many for what is pushed aside */
    static constexpr uint32 ArrowCount = 64 * 64 * 6;
};
