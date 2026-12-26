#pragma once

#include "Rendering/Objects/MInstanceScene.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// Gives the passes of a view the wind, and the shadow pages the casters that it moves
class LVulkanWindLibrary final
{
public: // Functions
    /** Writes the wind of Pass, now and when its view was last drawn, for its passes to read. Nothing when no mesh sways */
    static void Plan(FVulkanScenePass& Pass, const MInstanceScene& Instances);

    /** Adds the spheres of the casters that the wind moved since the view was last drawn to Changed, and tells Shadows which
     * levels follow them this frame */
    static void AddCasters(const FVulkanScenePass& Pass, const MInstanceScene& Instances, FVulkanShadowFrame& Shadows,
        TArray<MInstanceScene::FSphere>& Changed);

private: // Functions
    /** Wind as the shaders read it */
    [[nodiscard]] static struct FWindState MakeState(const struct FRenderWind& Wind);

    /** The levels that follow casters which move at most Moved centimeters in a frame, as bits */
    [[nodiscard]] static uint32 GetLevels(const FVulkanScenePass& Pass, int32 LevelCount, float Moved);
};
