#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"
#include "UI/Data/FUIFont.h"
#include "UI/UITypes.h"

// Draws the view tools over a view: the legend of the mode that is on, and the probe's reading by
// the mouse. A game's view and the editor's viewport draw them the same way:
//
//     SViewOverlay::Draw(Canvas, Font, *Debug, Views, Renderer, SUI::GetPixelScale());
//     SViewOverlay::DrawLegend(Canvas, Font, *Debug->FindCategory(Debug->GetMode()));
//     SViewOverlay::DrawProbe(Canvas, Font, Canvas.GetMousePosition(), Probe);
class SViewOverlay final
{
public: // Functions
    SViewOverlay() = delete;

    /**
     * Draws every view tool that Debug shows over Canvas's area, its mode one of Views: the mode's legend, the textures view, and the probe's
     * reading under the mouse. PixelScale is the view's pixels per point. Without Picture the probe is asked of Renderer
     * at once; with it, the probe reads Picture, and the pixel its next frame must ask for is returned
     */
    static TOptional<FVector2> Draw(const class SUICanvas& Canvas, FUIFont Font, const class MDebugDraw& Debug, const class MRenderViews& Views, class MRenderer& Renderer, FVector2 PixelScale, const class MTexture* Picture = nullptr);

    /**
     * Draws Mode's legend along the bottom of Canvas's area: its label, then a swatch and its meaning for each color;
     * nothing when it has no legend
     */
    static void DrawLegend(const class SUICanvas& Canvas, FUIFont Font, const struct FDebugCategory& Mode);

    /**
     * Draws Probe's reading next to At, a point of Canvas's area; without a reading, a note that the probe reads only
     * the modes that keep the scene's light
     */
    static void DrawProbe(
        const class SUICanvas& Canvas, FUIFont Font, FVector2 At, const TOptional<FLightProbe>& Probe);
};
