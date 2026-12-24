#include "UI/Library/FUIIconLoader.h"

#include "UI/Library/FUIIconPictures.h"
#include "UI/MUIIcons.h"

#include <imgui_internal.h>

const ImFontLoader& FUIIconLoader::Get()
{
    static const ImFontLoader Loader = []()
    {
        ImFontLoader Made;
        Made.Name = "Icons";
        Made.FontSrcGetGlyphIndexFromCodepoint = &FindGlyph;
        Made.FontBakedLoadGlyph = &LoadGlyph;
        return Made;
    }();
    return Loader;
}

int FUIIconLoader::FindGlyph(ImFontAtlas* Atlas, ImFontConfig* /*Source*/, ImWchar Character)
{
    return static_cast<const MUIIcons*>(Atlas->UserData)->FindPlace(Character) + 1;
}

bool FUIIconLoader::LoadGlyph(
    ImFontAtlas* Atlas, ImFontConfig* Source, ImFontBaked* Baked, void* /*Data*/, int Glyph, ImFontGlyph* OutGlyph, float* OutWidth)
{
    const FUIIconPicture& Picture = static_cast<MUIIcons*>(Atlas->UserData)->GetPicture(Glyph - 1);
    const float Zoom = Baked->Size / Baked->OwnerFont->Sources[0]->SizePixels;
    const float Height = Source->SizePixels * Zoom;
    const float Width = Height * static_cast<float>(Picture.Width) / static_cast<float>(Picture.Height);
    if (OutWidth != nullptr)
    {
        *OutWidth = Width;
        return true;
    }

    const float Density = Source->RasterizerDensity * Baked->RasterizerDensity;
    const int32 Columns = FMath::Max(FMath::RoundToInt(Width * Density), 1);
    const int32 Rows = FMath::Max(FMath::RoundToInt(Height * Density), 1);
    const ImFontAtlasRectId Room = ImFontAtlasPackAddRect(Atlas, Columns, Rows);
    if (Room == ImFontAtlasRectId_Invalid)
    {
        return false;
    }

    // An icon stands on the line of the text, moved by the offset of its source
    const float Bottom = FMath::Round(Baked->Ascent) + FMath::Round(Source->GlyphOffset.y * Zoom);
    OutGlyph->AdvanceX = Width;
    OutGlyph->X0 = 0.0f;
    OutGlyph->X1 = static_cast<float>(Columns) / Density;
    OutGlyph->Y0 = Bottom - static_cast<float>(Rows) / Density;
    OutGlyph->Y1 = Bottom;
    OutGlyph->Visible = true;
    OutGlyph->Colored = Picture.bColored;
    OutGlyph->PackId = Room;
    TArray<uint8> Pixels = FUIIconPictures::Resize(Picture, Columns, Rows);
    if (!Picture.bColored)
    {
        // White takes the color of the text
        for (int32 Index = 0; Index < Pixels.Num(); ++Index)
        {
            Pixels[Index] = Index % 4 == 3 ? Pixels[Index] : 255;
        }
    }
    ImFontAtlasBakedSetFontGlyphBitmap(
        Atlas, Baked, Source, OutGlyph, ImFontAtlasPackGetRect(Atlas, Room), Pixels.GetData(), ImTextureFormat_RGBA32, Columns * 4);
    return true;
}
