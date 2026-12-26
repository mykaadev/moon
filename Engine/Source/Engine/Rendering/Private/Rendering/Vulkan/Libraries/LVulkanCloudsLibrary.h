#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

// The clouds of a view's sky: one layer of shared noise images, with a shadow image
class LVulkanCloudsLibrary final
{
public: // Functions
    LVulkanCloudsLibrary() = delete;

    /** True when the clouds of Scene are seen: its sky is, and has some */
    [[nodiscard]] static bool IsDrawn(const struct FDrawScene& Scene);

    /** Writes the clouds of the view into Constants; makes their images the first time */
    static void WriteConstants(FVulkanScenePass& Pass, struct FCloudConstants& Constants);

    /** Records the shadow of the clouds when it changed, and before it their noise the first time */
    static void RecordShadow(FVulkanScenePass& Pass);

    /** Records the clouds in front of the scene's surfaces, into the image that the fog's pass reads */
    static void Record(FVulkanScenePass& Pass);

private: // Functions
    /** True when Scene has clouds, and a sky that lights it */
    [[nodiscard]] static bool HasClouds(const struct FDrawScene& Scene);

    /** Makes the images of the noise; nothing when they exist */
    static void ReserveNoise(class MVulkanDevice& Device, FVulkanCloudNoise& Noise);

    /** Records one image of the noise: a volume with Size texels to each side, or the weather for 0 */
    static void RecordNoise(FVulkanScenePass& Pass, struct FVulkanImage& Target, uint32 Size);

    /** Writes the light the clouds get into Constants: the sun's until it is down, then the moon */
    static void WriteLight(const FSceneView& View, struct FCloudConstants& Constants);

    /** Writes where the shadow's image of the view lies into Constants */
    static void WriteShadow(FVulkanScenePass& Pass, struct FCloudConstants& Constants);

    /** What is left of each part of Value past its whole number, from 0 to 1 */
    [[nodiscard]] static FVector2 GetPart(FVector2 Value);

    /** What the shaders get for Pass */
    [[nodiscard]] static struct FCloudMarchConstants GetConstants(const FVulkanScenePass& Pass);
};
