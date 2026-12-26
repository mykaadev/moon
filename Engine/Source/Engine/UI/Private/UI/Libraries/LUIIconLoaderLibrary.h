#pragma once

#include "Core/CoreMinimal.h"

struct ImFont;
struct ImFontAtlas;
struct ImFontBaked;
struct ImFontConfig;
struct ImFontGlyph;
struct ImFontLoader;

// Gives ImGui the pictures of icons as characters of a font, at the size that the text around them has
class LUIIconLoaderLibrary final
{
public: // Functions
    LUIIconLoaderLibrary() = delete;

    /** The functions that ImGui calls for the characters of icons. The atlas's UserData is its MUIIcons */
    [[nodiscard]] static const ImFontLoader& Get();

private: // Functions
    /** One more than the place of the icon of Character, or 0 when it is no icon */
    static int FindGlyph(ImFontAtlas* Atlas, ImFontConfig* Source, unsigned short Character);

    /** Puts the picture of the icon Glyph into Atlas for the size of Baked, or only gives its width */
    static bool LoadGlyph(ImFontAtlas* Atlas, ImFontConfig* Source, ImFontBaked* Baked, void* Data, int Glyph, ImFontGlyph* OutGlyph,
        float* OutWidth);
};
