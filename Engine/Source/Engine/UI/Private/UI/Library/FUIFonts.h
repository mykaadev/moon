#pragma once

#include "CoreMinimal.h"

struct ImFont;
struct ImFontConfig;

// Loads the UI's fonts into the ImGui font atlas: the embedded text, semibold and monospace fonts,
// with the icons merged into the text fonts, and fonts read from files. The atlas owns each font
class FUIFonts final
{
public: // Functions
    FUIFonts() = delete;

    /** Adds the body text font with the icons merged in. Null when the atlas refuses the data */
    [[nodiscard]] static ImFont* AddTextFont();

    /** Adds the semibold text font with the icons merged in. Null when the atlas refuses the data */
    [[nodiscard]] static ImFont* AddStrongFont();

    /** Adds the monospace font. Null when the atlas refuses the data */
    [[nodiscard]] static ImFont* AddMonoFont();

    /** Adds the font in Bytes, of which the atlas keeps a copy. Null when the atlas refuses the data */
    [[nodiscard]] static ImFont* AddFileFont(TArrayView<const uint8> Bytes);

    /** Line height of a text font for an em size, in the same units */
    [[nodiscard]] static float TextLineHeight(float EmSize) { return EmSize * InterLinePerEm; }

    /** Line height of the monospace font for an em size, in the same units */
    [[nodiscard]] static float MonoLineHeight(float EmSize) { return EmSize * MonoLinePerEm; }

private: // Functions
    /** Adds a text font from Data with the icons merged in. Null when the atlas refuses the data */
    [[nodiscard]] static ImFont* AddWithIcons(TArrayView<const uint8> Data, FStringView Name);

    /** Adds the font in Data under Name, at SizePixels, with the options in Config. Null when the atlas refuses the data */
    [[nodiscard]] static ImFont* Add(TArrayView<const uint8> Data, FStringView Name, float SizePixels, ImFontConfig& Config);

private: // Variables
    /** The size that offsets of merged fonts are relative to, in pixels. Any size works; fonts are drawn at the size each widget asks for */
    static constexpr float ReferenceSize = 16.0f;

    /** Line height of Inter for each em: (ascent - descent) / units per em = 2478 / 2048 */
    static constexpr float InterLinePerEm = 1.21f;

    /** Line height of JetBrains Mono for each em: (ascent - descent) / units per em = 1320 / 1000 */
    static constexpr float MonoLinePerEm = 1.32f;

    /** Size of an icon for each pixel of text line height: 14 px icons next to 12 px text */
    static constexpr float IconSizePerLine = 0.96f;

    /** Downward shift of icons for each pixel of text line height, so that they sit centered on the text */
    static constexpr float IconOffsetPerLine = 0.12f;
};
