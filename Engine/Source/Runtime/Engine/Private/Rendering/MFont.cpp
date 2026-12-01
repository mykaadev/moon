#include "Rendering/MFont.h"

MFont::MFont(TUniquePtr<MTexture> InAtlas, TArray<FGlyph> InGlyphs, float InPixelHeight, float InAscent, float InLineHeight)
    : Atlas(MoveTemp(InAtlas)), Glyphs(MoveTemp(InGlyphs)), PixelHeight(InPixelHeight), Ascent(InAscent), LineHeight(InLineHeight)
{
}

const MFont::FGlyph& MFont::GetGlyph(char Character) const
{
    if (Character < FirstCharacter || Character > LastCharacter)
    {
        return Glyphs['?' - FirstCharacter];
    }
    return Glyphs[Character - FirstCharacter];
}
