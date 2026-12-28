#pragma once

#include "Rendering/Objects/MInstanceScene.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// Gives the passes of a view the wind, and how far it moves each placed mesh
class LVulkanWindLibrary final
{
public: // Functions
    /** Writes the wind of Pass, now and when its view was last drawn, for its passes to read, and makes the map of what is
     * pushed aside. Nothing when no mesh sways and no overlay shows the wind */
    static void Plan(FVulkanScenePass& Pass, const MInstanceScene& Instances);

private: // Types
    /** What the shaders read of the wind of one view, in one buffer */
    struct FUpload;

private: // Functions
    /** Wind as the shaders read it. Its sources go to OutSources, which shaders find at Sources */
    [[nodiscard]] static struct FWindState MakeState(const FRenderWind& Wind, struct FWindSource* OutSources, VkDeviceAddress Sources);

    /** Makes the map of what is pushed aside, when Pass' view needs a new one; shaders find what pushes at Pushers */
    static void MakePushes(FVulkanScenePass& Pass, const FRenderWind& Now, const FRenderWind& Last, VkDeviceAddress Pushers);

    /** Copies the grids of Now and Last to the GPU that it does not hold yet, and tells OutNow and OutLast where they are */
    static void HoldGrids(FVulkanScenePass& Pass, const FRenderWind& Now, const FRenderWind& Last, struct FWindState& OutNow,
        struct FWindState& OutLast);

    /** Finds what the wind and what walks by do to each mesh of Pass' scene, for its culling and its shadow pages */
    static void MakeForces(FVulkanScenePass& Pass, const FRenderWind& Now, const FRenderWind& Last);

    /** Gives Map cells that reach Range centimeters from the eye; it forgets what it holds when they are others than before */
    static void SetPushRange(FVulkanPushMap& Map, float Range);

    /** The seconds from Last to Now */
    [[nodiscard]] static float GetPassed(const FRenderWind& Now, const FRenderWind& Last);

private: // Variables
    /** The fewest cells that the map of what is pushed aside has along each side, and the largest that one is, in centimeters:
     * a map that reaches farther has twice or four times as many */
    static constexpr int32 LeastPushCells = 128;
    static constexpr float LargestPushCell = 25.0f;

    /** After this many seconds a plant that was pushed aside has come a third of the way back, and after how many all of it */
    static constexpr float PushFades = 3.0f;
    static constexpr float PushLasts = FRenderWind::PushLasts;
};
