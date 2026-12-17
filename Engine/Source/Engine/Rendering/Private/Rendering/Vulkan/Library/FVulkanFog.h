#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// The air in front of a view's surfaces: haze, fog and clouds, drawn over the scene's light
class FVulkanFog final
{
public: // Functions
    FVulkanFog() = delete;

    /** True when Scene has a fog that its view shows */
    [[nodiscard]] static bool IsDrawn(const struct FDrawScene& Scene);

    /** Records the haze, the fog and the clouds over the scene's light. Nothing for a view without any */
    static void Record(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows);

private: // Functions
    /** What the shaders get for Pass, without the light shafts */
    [[nodiscard]] static struct FFogConstants GetConstants(const FVulkanScenePass& Pass);

    /** Records the share of the picture that is fog in shadow, for Constants to read */
    static void RecordShafts(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows, struct FFogConstants& Constants);
};
