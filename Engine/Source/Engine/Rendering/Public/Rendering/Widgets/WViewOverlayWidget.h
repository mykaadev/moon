#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"
#include "UI/Types/FUIFont.h"
#include "UI/Types/UITypes.h"

// Draws the view tools over a view: the mode's legend and the probe reading
class WViewOverlayWidget final
{
public: // Functions
    WViewOverlayWidget() = delete;

    /** Draws every view tool Debug shows over Canvas's area */
    static TOptional<FVector2> Draw(const class WUICanvasWidget& Canvas, FUIFont Font, const class SDebugDrawSubsystem& Debug, const class MRenderViewRegistry& Views, class MRenderer& Renderer, FVector2 PixelScale, const class ATextureAsset* Picture = nullptr);

    /** Draws the probe's reading of the pixel under the mouse when Debug shows it; returns the pixel it reads */
    static TOptional<FVector2> DrawProbeUnderMouse(const class WUICanvasWidget& Canvas, FUIFont Font, const class SDebugDrawSubsystem& Debug, const class MRenderViewRegistry& Views, class MRenderer& Renderer, FVector2 PixelScale, const class ATextureAsset* Picture = nullptr);

    /** Draws Mode's legend along the bottom of Canvas's area; nothing without a legend */
    static void DrawLegend(const class WUICanvasWidget& Canvas, FUIFont Font, const struct FDebugCategory& Mode);

    /** Draws Probe's reading next to At; without one, a note that it needs scene light */
    static void DrawProbe(
        const class WUICanvasWidget& Canvas, FUIFont Font, FVector2 At, const TOptional<FLightProbe>& Probe);
};
