#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"
#include "UI/Data/FUIFont.h"
#include "UI/UITypes.h"

// Draws the textures view: textures in GPU memory, largest first, with totals
class STextureOverlay final
{
public: // Functions
    STextureOverlay() = delete;

    /** While Debug shows the textures view, draws Renderer's texture lines at the top left */
    static void DrawIfShown(
        const class SUICanvas& Canvas, FUIFont Font, const class MDebugDraw& Debug, const class MRenderer& Renderer);

    /** The lines for Textures, largest first: total, per format, per texture, then the rest */
    [[nodiscard]] static TArray<FString> GetLines(TArrayView<const FResidentTexture> Textures);

public: // Variables
    /** The most textures listed one by one */
    static constexpr int32 MaxRows = 24;
};
