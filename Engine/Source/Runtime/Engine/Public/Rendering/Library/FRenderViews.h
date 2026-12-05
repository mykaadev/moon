#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"

// The light tools' debug categories, which the console's show switches: the false-color view
// of exposure, and the brightness probe under the mouse. Also the false-color ramp, so the
// legend shows the colors the view draws:
//
//     show exposure      each pixel colored by its stops from middle gray
//     show probe         the light under the mouse, in nits and EV
class FRenderViews final
{
public: // Functions
    FRenderViews() = delete;

    /** Adds the light tools' categories to Debug */
    static void AddCategories(class MDebugDraw& Debug);

    /** The false-color ramp's color for Stop, whole stops from middle gray; below LowestStop and above HighestStop it gives the ramp's end colors */
    [[nodiscard]] static FColor GetFalseColor(int32 Stop);

    /** Probe in one line, such as "5730 nits  EV 15.5  +0.4 stops" */
    [[nodiscard]] static FString Describe(const FLightProbe& Probe);

public: // Variables
    /** The categories' names, as the console's show and the setting debug.Show write them */
    static constexpr FStringView ExposureCategory = "exposure";
    static constexpr FStringView ProbeCategory = "probe";

    /** The darkest and brightest whole stops the ramp tells apart; past them, everything has the ramp's end colors */
    static constexpr int32 LowestStop = -5;
    static constexpr int32 HighestStop = 5;
};
