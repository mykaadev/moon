#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

// What turns a view's scene light into the picture: exposure, probe, bloom and tonemap
class FVulkanPostProcess final
{
public: // Functions
    FVulkanPostProcess() = delete;

    /** Measures the view's exposure, then reads the probe pixel's light if asked */
    static void RecordExposure(FVulkanScenePass& Pass);

    /** Records the view's bloom chain when the scene blooms: down, then back up */
    static void RecordBloom(FVulkanScenePass& Pass);

    /** Draws the view's light tonemapped over the target. Recorded inside the target's rendering */
    static void DrawTonemap(FVulkanScenePass& Pass);

    /** Reads into OutProbe the light the view's probe asked for, if it asked */
    static void ReadProbe(class MVulkanDevice& Device, FVulkanViewSlot& InFlight, TOptional<FLightProbe>& OutProbe);

    /** How the tonemap shows the image in the view Mode */
    [[nodiscard]] static ETonemapMode GetTonemapMode(ESceneViewMode Mode);

private:
    /** True when the scene's light is spread by bloom */
    [[nodiscard]] static bool HasBloom(const struct FDrawScene& Scene);

    /** Makes Images' bloom chain once, each image half the size of the one before */
    static void ReserveBloom(class MVulkanDevice& Device, FVulkanSceneImages& Images);
};
