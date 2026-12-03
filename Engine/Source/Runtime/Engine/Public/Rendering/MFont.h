#pragma once

#include "Assets/TAssetRef.h"
#include "CoreMinimal.h"
#include "Rendering/MTexture.h"

// A TrueType font, rendered once at one pixel height into a texture of glyphs. It covers
// the printable ASCII characters; any other character draws as '?'. Game code gets fonts
// from the asset manager and draws them with the renderer
//
//     TResult<TSharedPtr<MFont>> Hud = Application.GetAssets().LoadFont(FontId, 22.0f);
//     Renderer.DrawText(*Hud.GetValue(), "Score 480", {16.0f, 16.0f}, FColor::White());
class MFont final
{
public: // Functions
    MFont(const MFont&) = delete;
    MFont& operator=(const MFont&) = delete;

    /** The height the glyphs were rendered at, in pixels */
    [[nodiscard]] float GetPixelHeight() const { return PixelHeight; }

    /** The distance from one line of text to the next, in pixels */
    [[nodiscard]] float GetLineHeight() const { return LineHeight; }

private:
    // The renderer creates fonts and draws their glyphs
    friend class MRenderer;

    /** Where one glyph is in the atlas, and how it sits on the line */
    struct FGlyph final
    {
        /** Left edge in the atlas, in pixels */
        float AtlasX = 0.0f;

        /** Top edge in the atlas, in pixels */
        float AtlasY = 0.0f;

        /** Width, in pixels */
        float Width = 0.0f;

        /** Height, in pixels */
        float Height = 0.0f;

        /** Offset from the pen to the left edge of the glyph, in pixels */
        float OffsetX = 0.0f;

        /** Offset from the baseline to the top edge of the glyph, in pixels; negative is above */
        float OffsetY = 0.0f;

        /** How far the pen moves after the glyph, in pixels */
        float Advance = 0.0f;
    };

    /** Constructor */
    MFont(TUniquePtr<MTexture> InAtlas, TArray<FGlyph> InGlyphs, float InPixelHeight, float InAscent, float InLineHeight);

    /** The glyph of Character, or of '?' when the font does not cover Character */
    [[nodiscard]] const FGlyph& GetGlyph(char Character) const;

private: // Variables
    /** The first character in the atlas */
    static constexpr char FirstCharacter = 32;

    /** The last character in the atlas */
    static constexpr char LastCharacter = 126;

    /** The texture that holds every glyph */
    TUniquePtr<MTexture> Atlas;

    /** One glyph per character from FirstCharacter to LastCharacter */
    TArray<FGlyph> Glyphs;

    /** The height the glyphs were rendered at, in pixels */
    float PixelHeight = 0.0f;

    /** The distance from the top of a line to its baseline, in pixels */
    float Ascent = 0.0f;

    /** The distance from one line to the next, in pixels */
    float LineHeight = 0.0f;
};

// A reference to a font holds a Font asset
template <>
struct TAssetTypeName<MFont>
{
    static constexpr FStringView Name = "Font";
};
