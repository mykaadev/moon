#include "UI/Libraries/LUIGlyphsLibrary.h"

#include "UI/Libraries/LUIFontsLibrary.h"
#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"

#include <imgui_internal.h>

void LUIGlyphsLibrary::DrawCentered(ImDrawList& DrawList, ImVec2 Center, FStringView Text, ImU32 Color)
{
    const ImFontGlyph* const Glyph = ImGui::GetFontBaked()->FindGlyph(GetFirst(Text));
    const ImVec2 Middle = Glyph != nullptr ? GetVisibleMiddle(*Glyph) : ImVec2(ImGui::GetFontSize() * 0.5f, ImGui::GetFontSize() * 0.5f);
    const ImVec2 Position(LMathLibrary::Round(Center.x - Middle.x), LMathLibrary::Round(Center.y - Middle.y));
    DrawList.AddText(Position, Color, LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text));
}

void LUIGlyphsLibrary::DrawIcon(ImDrawList& DrawList, ImVec2 Center, FUIIcon Icon, float Side, ImU32 Color)
{
    const FString Text = LUILibrary::IconText(Icon);
    const MUIFontScope Scope(EUIFont::Text);
    ImFont* const Font = ImGui::GetFont();
    const float Size = Side / LUIFontsLibrary::IconSizePerLine;
    const ImFontGlyph* const Glyph = Font->GetFontBaked(Size)->FindGlyph(GetFirst(Text));
    if (Glyph != nullptr)
    {
        const ImVec2 Position(LMathLibrary::Round(Center.x - (Glyph->X0 + Glyph->X1) * 0.5f), LMathLibrary::Round(Center.y - (Glyph->Y0 + Glyph->Y1) * 0.5f));
        DrawList.AddText(Font, Size, Position, Color, LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text));
    }
}

ImWchar LUIGlyphsLibrary::GetFirst(FStringView Text)
{
    unsigned int Character = 0;
    ImTextCharFromUtf8(&Character, LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text));
    return static_cast<ImWchar>(Character);
}

ImVec2 LUIGlyphsLibrary::GetVisibleMiddle(const ImFontGlyph& Glyph)
{
    const ImVec2 BoxMiddle((Glyph.X0 + Glyph.X1) * 0.5f, (Glyph.Y0 + Glyph.Y1) * 0.5f);
    const ImTextureData* const Texture = ImGui::GetIO().Fonts->TexData;
    if (Texture == nullptr || Texture->Pixels == nullptr)
    {
        return BoxMiddle;
    }
    const int32 Left = static_cast<int32>(Glyph.U0 * static_cast<float>(Texture->Width) + 0.5f);
    const int32 Right = static_cast<int32>(Glyph.U1 * static_cast<float>(Texture->Width) + 0.5f);
    const int32 Top = static_cast<int32>(Glyph.V0 * static_cast<float>(Texture->Height) + 0.5f);
    const int32 Bottom = static_cast<int32>(Glyph.V1 * static_cast<float>(Texture->Height) + 0.5f);
    if (Right <= Left || Bottom <= Top || Right > Texture->Width || Bottom > Texture->Height)
    {
        return BoxMiddle;
    }

    // The first and last rows and columns with a pixel at least half covered
    static constexpr unsigned char HalfCovered = 128;
    int32 FirstRow = Bottom, LastRow = Top - 1, FirstColumn = Right, LastColumn = Left - 1;
    for (int32 Y = Top; Y < Bottom; ++Y)
    {
        for (int32 X = Left; X < Right; ++X)
        {
            const int32 Pixel = Y * Texture->Width + X;
            const unsigned char Alpha = Texture->Format == ImTextureFormat_Alpha8 ? Texture->Pixels[Pixel] : Texture->Pixels[Pixel * 4 + 3];
            if (Alpha >= HalfCovered)
            {
                FirstRow = LMathLibrary::Min(FirstRow, Y);
                LastRow = LMathLibrary::Max(LastRow, Y);
                FirstColumn = LMathLibrary::Min(FirstColumn, X);
                LastColumn = LMathLibrary::Max(LastColumn, X);
            }
        }
    }
    if (LastRow < FirstRow)
    {
        return BoxMiddle;
    }
    const float ScaleX = (Glyph.X1 - Glyph.X0) / static_cast<float>(Right - Left);
    const float ScaleY = (Glyph.Y1 - Glyph.Y0) / static_cast<float>(Bottom - Top);
    return ImVec2(Glyph.X0 + (static_cast<float>(FirstColumn + LastColumn + 1 - 2 * Left) * 0.5f) * ScaleX, Glyph.Y0 + (static_cast<float>(FirstRow + LastRow + 1 - 2 * Top) * 0.5f) * ScaleY);
}
