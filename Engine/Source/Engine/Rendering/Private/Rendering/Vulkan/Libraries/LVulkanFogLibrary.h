#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// The air in front of a view's surfaces: haze, fog and clouds, drawn over the scene's light
class LVulkanFogLibrary final
{
public: // Functions
    LVulkanFogLibrary() = delete;

    /** True when Scene has a fog that its view shows */
    [[nodiscard]] static bool IsDrawn(const struct FDrawScene& Scene);

    /** Records the haze, the fog and the clouds over the scene's light. Nothing for a view without any */
    static void Record(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows);

    /** What the shaders get for Pass, without the light shafts */
    [[nodiscard]] static struct FFogConstants GetConstants(const FVulkanScenePass& Pass);

    /** The part of that which comes from Fog alone. It reads no image, so it is there before the tables of the sky are */
    [[nodiscard]] static struct FFogConstants GetFogAlone(const struct FRenderFog& Fog);

private: // Functions
    /** Records the share of the picture that is fog in shadow, for Constants to read */
    static void RecordShafts(FVulkanScenePass& Pass, struct FFogConstants& Constants);
};
