#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

// What turns a view's scene light into the picture: exposure, probe, bloom and tonemap
class LVulkanPostProcessLibrary final
{
public: // Functions
    LVulkanPostProcessLibrary() = delete;

    /** Measures the view's exposure, then reads the probe pixel's light if asked */
    static void RecordExposure(FVulkanScenePass& Pass);

    /** Records the view's bloom chain when the scene blooms: down, then back up */
    static void RecordBloom(FVulkanScenePass& Pass);

    /** Tonemaps the view's light into an image and runs the view's post processes over it, when it has some */
    static void RecordPostProcesses(FVulkanScenePass& Pass);

    /** Draws the view's light tonemapped, or its last post process, over the target. Inside the target's rendering */
    static void DrawTonemap(FVulkanScenePass& Pass);

    /** Keeps the light that this frame alone saw at the probe's pixel, before its edges are smoothed, if the view's probe asked */
    static void ProbeSeen(FVulkanScenePass& Pass);

    /** Reads into OutProbe the light the view's probe asked for, if it asked */
    static void ReadProbe(class MVulkanDevice& Device, FVulkanViewSlot& InFlight, TOptional<FLightProbe>& OutProbe);

    /** How the tonemap shows the image in the view Mode */
    [[nodiscard]] static ETonemapMode GetTonemapMode(ESceneViewMode Mode);

    /** Writes what post processes and overlays read the depth of the view with, and gives its address */
    [[nodiscard]] static VkDeviceAddress WriteScene(FVulkanScenePass& Pass);

private:
    /** Display, whose values are those of the display already, over Background as much as its alpha says */
    [[nodiscard]] static FColor ToColor(const FLinearColor& Display, FColor Background);

    /** What the probe shader gets to read the probe's pixel of Image */
    [[nodiscard]] static struct FProbeConstants MakeProbe(const FVulkanScenePass& Pass, const struct FVulkanImage& Image);

    /** What the tonemap reads for the view */
    [[nodiscard]] static FTonemapConstants GetTonemapConstants(const FVulkanScenePass& Pass);

    /** How many of the view's post processes run: those that a pipeline was made for, in the lit view */
    [[nodiscard]] static int32 CountPostProcesses(const FVulkanScenePass& Pass);

    /** Whether the post process Run has a pipeline */
    [[nodiscard]] static bool HasPipeline(const FVulkanScenePass& Pass, const FPostProcessRun& Run);

    /** Makes Images' two post process pictures once, the size of the light */
    static void ReservePost(class MVulkanDevice& Device, FVulkanSceneImages& Images);

    /** True when the scene's light is spread by bloom */
    [[nodiscard]] static bool HasBloom(const struct FDrawScene& Scene);

    /** Makes Images' bloom chain once, each image half the size of the one before */
    static void ReserveBloom(class MVulkanDevice& Device, FVulkanSceneImages& Images);
};
