#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"
#include "UI/UITypes.h"

// Draws the view tools over a view: the legend of the mode that is on, and the probe's reading by
// the mouse. A game's view and the editor's viewport draw them the same way:
//
//     SViewOverlay::DrawLegend(Painter, Font, *Debug->FindCategory(Debug->GetMode()));
//     SViewOverlay::DrawProbe(Painter, Font, Painter.GetMousePosition(), Probe);
class SViewOverlay final
{
public: // Functions
    SViewOverlay() = delete;

    /**
     * Draws Mode's legend along the bottom of Painter's area: its label, then a swatch and its meaning for each color;
     * nothing when it has no legend
     */
    static void DrawLegend(const class SUIPainter& Painter, FUIFont Font, const struct FDebugCategory& Mode);

    /**
     * Draws Probe's reading next to At, a point of Painter's area; without a reading, a note that the probe reads only
     * the modes that keep the scene's light
     */
    static void DrawProbe(
        const class SUIPainter& Painter, FUIFont Font, FVector2 At, const TOptional<FLightProbe>& Probe);
};
