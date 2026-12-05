#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"

// The light tools' debug categories, which the console's show switches: the false-color view
// of exposure, the brightness probe under the mouse, and the reach of point and spot lights.
// Also the false-color ramp, so the legend shows the colors the view draws:
//
//     show exposure      each pixel colored by its stops from middle gray
//     show probe         the light under the mouse, in nits and EV
//     show lights        a ball around each point light's reach, the cones of each spot light
class FLightDebug final
{
public: // Functions
    FLightDebug() = delete;

    /** Adds the light tools' categories to Debug */
    static void AddCategories(class MDebugDraw& Debug);

    /** The false-color ramp's color for Stop, whole stops from middle gray; below LowestStop and above HighestStop it gives the ramp's end colors */
    [[nodiscard]] static FColor GetFalseColor(int32 Stop);

    /** Draws where Light reaches with Renderer's depth-tested lines: three circles of a ball for a point light; for a spot light, its outer cone out to its range and the rim of its inner cone */
    static void DrawRange(class MRenderer& Renderer, const FRenderLight& Light);

    /** Probe in one line, such as "5730 nits  EV 15.5  +0.4 stops" */
    [[nodiscard]] static FString Describe(const FLightProbe& Probe);

public: // Variables
    /** The categories' names, as the console's show and the setting debug.Show write them */
    static constexpr FStringView ExposureCategory = "exposure";
    static constexpr FStringView ProbeCategory = "probe";
    static constexpr FStringView RangesCategory = "lights";

    /** The color the reach of lights is drawn in */
    static constexpr uint32 RangeColor = 0xF29E4C;

    /** The darkest and brightest whole stops the ramp tells apart; past them, everything has the ramp's end colors */
    static constexpr int32 LowestStop = -5;
    static constexpr int32 HighestStop = 5;

private: // Functions
    /** Draws with Renderer's depth-tested lines the circle around Center of Radius, in the plane of A and B, square unit vectors */
    static void DrawCircle(class MRenderer& Renderer, const FVector& Center, const FVector& A, const FVector& B, float Radius);
};
