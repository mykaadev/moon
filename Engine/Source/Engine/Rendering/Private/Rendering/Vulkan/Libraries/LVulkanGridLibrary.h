#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// The grid drawn over a 3D scene to the horizon, hidden where the scene is nearer
class LVulkanGridLibrary final
{
public: // Functions
    LVulkanGridLibrary() = delete;

    /** Records the grid the scene asks for, tested against the scene's depth; nothing without one */
    static void Draw(FVulkanScenePass& Pass);

private:
    /** What the shader gets for the grid of Pass's scene, over a target Size */
    [[nodiscard]] static struct FGridConstants MakeConstants(const FVulkanScenePass& Pass, FVector2 Size);

    /** Vector along Grid's two sides and up from its plane */
    [[nodiscard]] static FVector ToPlane(const struct FRenderGrid& Grid, const FVector& Vector);

    /** How far Location is from the corner Grid's squares are counted from, along Side, in centimeters */
    [[nodiscard]] static double GetDistance(const struct FRenderGrid& Grid, const FVector& Location, const FVector& Side);
};
