#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"

// The renderer's views, as debug categories that the console's show and the editor's view menu
// switch: the modes, each a whole way of drawing the scene, and the overlays drawn over it. A view
// owner reads the mode that is on and hands it to its scene view:
//
//     show exposure      each pixel colored by its stops from middle gray
//     show complexity    each pixel colored by the layers of surface it drew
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

    /** The mode named Mode; a name that is no renderer mode gives the lit scene */
    [[nodiscard]] static ESceneViewMode FindMode(FStringView Mode);

    /** The colors that Mode's shaders draw with, in display space; in Complexity one color, what each layer of surface adds */
    [[nodiscard]] static TArrayView<const FColor> GetRamp(ESceneViewMode Mode);

    /** What a view in Mode is cleared to: black in Complexity, where layers add up from nothing, otherwise Usual */
    [[nodiscard]] static FColor GetBackground(ESceneViewMode Mode, FColor Usual);

    /** The false-color ramp's color for Stop, whole stops from middle gray; below LowestStop and above HighestStop it gives the ramp's end colors */
    [[nodiscard]] static FColor GetFalseColor(int32 Stop);

    /** Probe in one line, such as "5730 nits  EV 15.5  +0.4 stops" */
    [[nodiscard]] static FString Describe(const FLightProbe& Probe);

    /** The color of a pixel that drew Layers layers of surface in Complexity: each layer's color added, each channel stopping at full */
    [[nodiscard]] static FColor GetComplexityColor(int32 Layers);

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

    /** The wireframe mode's name, as the console's show and the editor's view bar use it */
    static constexpr FStringView WireframeMode = "wireframe";

    /** The darkest and brightest whole stops the ramp tells apart; past them, everything has the ramp's end colors */
    static constexpr int32 LowestStop = -5;
    static constexpr int32 HighestStop = 5;

private:
    /** Every mode, in menu order */
    static const FModeView Modes[];
};
