#pragma once

#include "Core/CoreMinimal.h"

struct ImFont;
struct ImFontConfig;

// Loads the UI fonts into the ImGui atlas
class LUIFontsLibrary final
{
public: // Functions
    LUIFontsLibrary() = delete;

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

public: // Variables
    /** Size of an icon for each pixel of text line height: 14 px icons next to 12 px text */
    static constexpr float IconSizePerLine = 0.96f;

private: // Functions
    /** Adds a text font from Data with the icons merged in. Null when the atlas refuses the data */
    [[nodiscard]] static ImFont* AddWithIcons(TArrayView<const uint8> Data, FStringView Name);

    /** Adds the font in Data as Name at SizePixels with Config; null when the atlas refuses it */
    [[nodiscard]] static ImFont* Add(TArrayView<const uint8> Data, FStringView Name, float SizePixels, ImFontConfig& Config);

private: // Variables
    /** The size in pixels that merged font offsets are relative to; any size works */
    static constexpr float ReferenceSize = 16.0f;

    /** Line height of Inter for each em: (ascent - descent) / units per em = 2478 / 2048 */
    static constexpr float InterLinePerEm = 1.21f;

    /** Line height of JetBrains Mono for each em: (ascent - descent) / units per em = 1320 / 1000 */
    static constexpr float MonoLinePerEm = 1.32f;

    /** Downward shift of icons per pixel of text line height, to center them on the text */
    static constexpr float IconOffsetPerLine = 0.12f;
};
