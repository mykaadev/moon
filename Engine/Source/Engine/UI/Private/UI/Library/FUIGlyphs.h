#pragma once

#include "CoreMinimal.h"

#include <imgui.h>

// Where a glyph's visible shape sits, so icons are centered on what the eye sees rather than on the font's line
class FUIGlyphs final
{
public: // Functions
    FUIGlyphs() = delete;

    /** Draws the one-character Text with its visible shape centered on Center, on whole pixels */
    static void DrawCentered(ImDrawList& DrawList, ImVec2 Center, FStringView Text, ImU32 Color);

private: // Functions
    /** The first character of Text */
    [[nodiscard]] static ImWchar GetFirst(FStringView Text);

    /** The middle of Glyph's visible shape, from where its text is drawn: the font atlas's pixels of the glyph, without
        the empty rows and columns that the atlas keeps around it */
    [[nodiscard]] static ImVec2 GetVisibleMiddle(const ImFontGlyph& Glyph);
};
