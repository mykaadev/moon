#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"
#include "UI/Types/FUIFont.h"
#include "UI/Types/UITypes.h"

// Draws the textures view: textures in GPU memory, largest first, with totals
class WTextureOverlayWidget final
{
public: // Functions
    WTextureOverlayWidget() = delete;

    /** While Debug shows the textures view, draws Renderer's texture lines at the top left */
    static void DrawIfShown(
        const class WUICanvasWidget& Canvas, FUIFont Font, const class SDebugDrawSubsystem& Debug, const class MRenderer& Renderer);

    /** The lines for Textures, largest first: total, per format, per texture, then the rest */
    [[nodiscard]] static TArray<FString> GetLines(TArrayView<const FResidentTexture> Textures);

public: // Variables
    /** The most textures listed one by one */
    static constexpr int32 MaxRows = 24;
};
