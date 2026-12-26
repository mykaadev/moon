#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Style/Types/FUIIcon.h"

#include <imgui.h>

// Where a glyph's visible shape sits, so icons are centered on what the eye sees
class LUIGlyphsLibrary final
{
public: // Functions
    LUIGlyphsLibrary() = delete;

    /** Draws the one-character Text with its visible shape centered on Center, on whole pixels */
    static void DrawCentered(ImDrawList& DrawList, ImVec2 Center, FStringView Text, ImU32 Color);

    /** Draws Icon with its picture Side pixels high around Center, on whole pixels */
    static void DrawIcon(ImDrawList& DrawList, ImVec2 Center, FUIIcon Icon, float Side, ImU32 Color);

private: // Functions
    /** The first character of Text */
    [[nodiscard]] static ImWchar GetFirst(FStringView Text);

    /** The middle of Glyph's visible shape, ignoring the empty atlas rows and columns around it */
    [[nodiscard]] static ImVec2 GetVisibleMiddle(const ImFontGlyph& Glyph);
};
