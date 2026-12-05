#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"

// The renderer's views, as debug categories that the console's show and the editor's view menu
// switch: the modes, each a whole way of drawing the scene, and the overlays drawn over it. A view
// owner reads the mode that is on and hands it to its scene view:
//
//     show exposure      each pixel colored by its stops from middle gray
//     show probe         the light under the mouse, in nits and EV
//     show lit           back to the lit scene
//
//     FRenderViews::ApplyViews(Debug->GetMode(), Frame.Scene);
class FRenderViews final
{
public: // Functions
    FRenderViews() = delete;

    /** Adds the renderer's modes and overlays to Debug, with the legends of the modes that draw a ramp of colors */
    static void AddViews(class MDebugDraw& Debug);

    /** Sets View to draw the mode named Mode; a name that is no renderer mode draws the lit scene */
    static void ApplyViews(FStringView Mode, FSceneView& View);

    /** The false-color ramp's color for Stop, whole stops from middle gray; below LowestStop and above HighestStop it gives the ramp's end colors */
    [[nodiscard]] static FColor GetFalseColor(int32 Stop);

    /** Probe in one line, such as "5730 nits  EV 15.5  +0.4 stops" */
    [[nodiscard]] static FString Describe(const FLightProbe& Probe);

private:
    // A mode: its names and how the scene draws it
    struct FModeView final
    {
        /** The name that the console's show uses */
        FStringView Name;

        /** The name in menus and the legend's title */
        FStringView Label;

        /** How the scene draws it */
        ESceneViewMode ViewMode = ESceneViewMode::Lit;
    };

public: // Variables
    /** The brightness probe's name, as the console's show and the setting debug.Show write it */
    static constexpr FStringView ProbeCategory = "probe";

    /** The wireframe mode's name, for views that outline what the scene does not draw, such as sprites */
    static constexpr FStringView WireframeMode = "wireframe";

    /** The darkest and brightest whole stops the ramp tells apart; past them, everything has the ramp's end colors */
    static constexpr int32 LowestStop = -5;
    static constexpr int32 HighestStop = 5;

private:
    /** Every mode, in menu order */
    static const FModeView Modes[];
};
