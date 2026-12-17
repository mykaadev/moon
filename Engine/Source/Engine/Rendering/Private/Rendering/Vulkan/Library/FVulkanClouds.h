#pragma once

#include "CoreMinimal.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

// The clouds of a view's sky: one layer around the planet, made of images of noise that every view shares. They are
// followed along the way through each pixel in an image of half the size, which the fog's pass puts over the picture, and
// throw a shadow that surfaces and the fog read from an image around the eye
//
//     FVulkanClouds::WriteConstants(Pass, Constants.Clouds); // with the rest of the scene's constants
//     FVulkanClouds::RecordShadow(Pass);                     // before the meshes
//     FVulkanClouds::Record(Pass);                           // after the last meshes, before the fog
class FVulkanClouds final
{
public: // Functions
    FVulkanClouds() = delete;

    /** True when the clouds of Scene are seen: its sky is, and has some */
    [[nodiscard]] static bool IsDrawn(const struct FDrawScene& Scene);

    /** Writes the clouds of the view into Constants; makes their images the first time. Nothing for a view without */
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

    /** Writes the light that the clouds get into Constants: the sky's sun until it is down for the highest of them too, then the moon */
    static void WriteLight(const FSceneView& View, struct FCloudConstants& Constants);

    /** Writes where the shadow's image of the view lies into Constants, and has it made again when that changed */
    static void WriteShadow(FVulkanScenePass& Pass, struct FCloudConstants& Constants);

    /** What is left of each part of Value past its whole number, from 0 to 1 */
    [[nodiscard]] static FVector2 GetPart(FVector2 Value);

    /** What the shaders get for Pass */
    [[nodiscard]] static struct FCloudMarchConstants GetConstants(const FVulkanScenePass& Pass);
};
