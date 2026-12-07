#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

// What turns a view's image of scene light into the picture: the exposure measured from it, the
// light probe that reads one pixel of it, the bloom spread from it, and the tonemap that draws it
// over the target
//
//     FVulkanPostProcess::RecordExposure(Pass);
//     FVulkanPostProcess::RecordBloom(Pass);
//     // ... inside the target's rendering ...
//     FVulkanPostProcess::DrawTonemap(Pass);
class FVulkanPostProcess final
{
public: // Functions
    FVulkanPostProcess() = delete;

    /** Measures the view's exposure from what was drawn, unless its view mode shows the colors as they are, then reads
     *  the light at the probe's pixel if the scene asks */
    static void RecordExposure(FVulkanScenePass& Pass);

    /** Records the bloom chain of the view's light, when the scene blooms: down to the smallest image, then back up.
     *  Makes the chain the first time */
    static void RecordBloom(FVulkanScenePass& Pass);

    /** Draws the view's light tonemapped over the target. Recorded inside the target's rendering */
    static void DrawTonemap(FVulkanScenePass& Pass);

    /** Reads into OutProbe the light the view's probe asked for in its finished frame slot InFlight, if it asked */
    static void ReadProbe(class MVulkanDevice& Device, FVulkanViewSlot& InFlight, TOptional<FLightProbe>& OutProbe);

    /** How the tonemap shows the image in the view Mode */
    [[nodiscard]] static ETonemapMode GetTonemapMode(ESceneViewMode Mode);

private:
    /** True when the scene's light is spread by bloom */
    [[nodiscard]] static bool HasBloom(const struct FDrawScene& Scene);

    /** Makes Images' bloom chain, once: each image half the size of the one before, while the smaller side stays large
     *  enough */
    static void ReserveBloom(class MVulkanDevice& Device, FVulkanSceneImages& Images);

    /** Records one draw of Pipeline over the whole of Target, reading what Constants name; with bLoad it keeps what
     *  Target holds */
    static void DrawOver(FVulkanScenePass& Pass, struct FVulkanImage& Target, EScenePipeline Pipeline,
        const FBloomConstants& Constants, bool bLoad);
};
