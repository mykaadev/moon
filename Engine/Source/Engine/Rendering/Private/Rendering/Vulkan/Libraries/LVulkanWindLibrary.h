#pragma once

#include "Rendering/Objects/MInstanceScene.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// Gives the passes of a view the wind, and the shadow pages the casters that it moves
class LVulkanWindLibrary final
{
public: // Functions
    /** Writes the wind of Pass, now and when its view was last drawn, for its passes to read, and makes the map of what is
     * pushed aside. Nothing when no mesh sways */
    static void Plan(FVulkanScenePass& Pass, const MInstanceScene& Instances);

    /** Adds the spheres of the casters that the wind moved since the view was last drawn to Changed, and tells Shadows which
     * levels follow them this frame */
    static void AddCasters(const FVulkanScenePass& Pass, const MInstanceScene& Instances, FVulkanShadowFrame& Shadows,
        TArray<MInstanceScene::FSphere>& Changed);

private: // Types
    /** What the shaders read of the wind of one view, in one buffer */
    struct FUpload;

private: // Functions
    /** Wind as the shaders read it. Its sources go to OutSources, which shaders find at Sources */
    [[nodiscard]] static struct FWindState MakeState(const FRenderWind& Wind, struct FWindSource* OutSources, VkDeviceAddress Sources);

    /** Makes the map of what is pushed aside, when Pass' view needs a new one; shaders find what pushes at Pushers */
    static void MakePushes(FVulkanScenePass& Pass, const FRenderWind& Now, const FRenderWind& Last, VkDeviceAddress Pushers);

    /** Adds the spheres of the casters near a source that changed, or that are pushed aside, to Changed */
    static void AddDisturbed(const FVulkanScenePass& Pass, const MInstanceScene& Instances, const FRenderWind& Now,
        const FRenderWind& Last, TArray<MInstanceScene::FSphere>& Changed);

    /** The seconds from Last to Now */
    [[nodiscard]] static float GetPassed(const FRenderWind& Now, const FRenderWind& Last);

    /** The levels that follow casters which move at most Moved centimeters in a frame, as bits */
    [[nodiscard]] static uint32 GetLevels(const FVulkanScenePass& Pass, int32 LevelCount, float Moved);

private: // Variables
    /** How many cells the map of what is pushed aside has along each side, how large one is, in centimeters, and its bytes.
     * Pushes.slang has the same */
    static constexpr int32 PushCells = 128;
    static constexpr float PushCellSize = 25.0f;
    static constexpr uint64 PushMapBytes = static_cast<uint64>(PushCells) * PushCells * 16;

    /** After this many seconds a plant that was pushed aside has come a third of the way back, and after how many all of it */
    static constexpr float PushFades = 3.0f;
    static constexpr float PushLasts = FRenderWind::PushLasts;
};
