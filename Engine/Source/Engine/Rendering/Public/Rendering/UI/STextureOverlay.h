#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"
#include "UI/Data/FUIFont.h"
#include "UI/UITypes.h"

// Draws the textures view over a view while it is on: the textures in GPU memory, largest first,
// with their format, size, sizes held and megabytes, under a total for each format. A game's view
// and the editor's viewport draw it the same way:
//
//     STextureOverlay::DrawIfShown(Canvas, Font, *Debug, Renderer);
//
//     Textures  3 resident  2.68 MB
//       BC7      2   1.34 MB
//       RGBA8    1   1.34 MB
//     Rock         BC7 sRGB    1024x1024   11 mips   1.33 MB
class STextureOverlay final
{
public: // Functions
    STextureOverlay() = delete;

    /**
     * While Debug shows the textures view, draws the lines of Renderer's textures in a box at the top left of Canvas's
     * area
     */
    static void DrawIfShown(
        const class SUICanvas& Canvas, FUIFont Font, const class MDebugDraw& Debug, const class MRenderer& Renderer);

    /**
     * The lines the box shows for Textures, which come largest first: the total, one per format in use, then one per
     * texture up to MaxRows and a line for the rest
     */
    [[nodiscard]] static TArray<FString> GetLines(TArrayView<const FResidentTexture> Textures);

public: // Variables
    /** The most textures listed one by one */
    static constexpr int32 MaxRows = 24;
};
