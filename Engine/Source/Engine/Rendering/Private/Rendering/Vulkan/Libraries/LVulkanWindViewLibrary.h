#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// Draws the wind over the ground of a 3D scene, for the overlays that show it
class LVulkanWindViewLibrary final
{
public: // Functions
    LVulkanWindViewLibrary() = delete;

    /** Adds the arrows that the scene asks for to its debug shapes, once its depth can be read; nothing without a wind */
    static void AddArrows(FVulkanScenePass& Pass);

    /** Records the colors that the scene asks for over what is drawn; nothing without a wind */
    static void DrawColors(FVulkanScenePass& Pass);

private: // Functions
    /** What both take, but for the size of the picture and the place of the shapes */
    [[nodiscard]] static struct FWindViewConstants MakeConstants(FVulkanScenePass& Pass);

private: // Variables
    /** The bits of FWindViewConstants::Shown, as WindView.slang has them */
    static constexpr uint32 ShowArrows = 1;
    static constexpr uint32 ShowGusts = 2;
    static constexpr uint32 ShowPushes = 4;

    /** The groups of 8 by 8 cells along each side of a square of cells, and the squares: five sizes for the wind, and one for what
     * is pushed aside */
    static constexpr uint32 CellGroups = 8;
    static constexpr uint32 CellSquares = 6;
};
