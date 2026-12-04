#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"
#include "UI/UITypes.h"

// Draws the light tools over a view: the false-color legend, and the probe's reading by the
// mouse. A game's view and the editor's viewport draw them the same way:
//
//     SLightOverlay::DrawLegend(Painter, Font);
//     SLightOverlay::DrawProbe(Painter, Font, Painter.GetMousePosition(), Probe);
class SLightOverlay final
{
public: // Functions
    SLightOverlay() = delete;

    /** Draws the false-color legend along the bottom of Painter's area: a swatch and its stops for each color */
    static void DrawLegend(const class SUIPainter& Painter, FUIFont Font);

    /** Draws Probe's reading next to At, a point of Painter's area */
    static void DrawProbe(const class SUIPainter& Painter, FUIFont Font, FVector2 At, const FLightProbe& Probe);
};
