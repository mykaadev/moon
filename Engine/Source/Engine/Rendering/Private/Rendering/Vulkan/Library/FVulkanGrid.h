#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// The grid drawn over a 3D scene to the horizon, hidden where the scene is nearer: one triangle over
// the picture, whose pixels work out the lines they see
//
//     // ... inside the target's rendering, after the scene's passes ...
//     FVulkanGrid::Draw(Pass);
class FVulkanGrid final
{
public: // Functions
    FVulkanGrid() = delete;

    /** Records the grid the scene asks for over its part of the target, tested against the scene's depth; nothing without one */
    static void Draw(FVulkanScenePass& Pass);

private:
    /** What the shader gets for the grid of Pass's scene, over a part of the target Size pixels wide and high */
    [[nodiscard]] static struct FGridConstants MakeConstants(const FVulkanScenePass& Pass, FVector2 Size);

    /** Vector along Grid's two sides and up from its plane */
    [[nodiscard]] static FVector ToPlane(const struct FRenderGrid& Grid, const FVector& Vector);

    /** How far Location is from the corner Grid's squares are counted from, along Side, in centimeters */
    [[nodiscard]] static double GetDistance(const struct FRenderGrid& Grid, const FVector& Location, const FVector& Side);
};
