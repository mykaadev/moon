#include "UI/Widgets/SUI.h"
#include "UI/Library/FUIStyles.h"

#include "UI/Library/FUIImGui.h"
#include "UI/MUIContext.h"

#include <cfloat>
#include <cstring>
#include <imgui_internal.h>

// The longest text a text field holds, in bytes
static constexpr int32 MaxTextFieldLength = 1023;

// The colors of a button of each kind
struct FUIButtonColors final
{
    FColor Fill;
    FColor Hovered;
    FColor Pressed;
    FColor Border;
    FColor Text;
};

// Where a glyph's visible shape sits, so icons are centered on what the eye sees rather than on the font's line
class FUIGlyphs final
{
public: // Functions
    FUIGlyphs() = delete;

    /** The first character of Text */
    [[nodiscard]] static ImWchar GetFirst(FStringView Text)
    {
        unsigned int Character = 0;
        ImTextCharFromUtf8(&Character, FUIImGui::Begin(Text), FUIImGui::End(Text));
        return static_cast<ImWchar>(Character);
    }

    /** The middle of Glyph's visible shape, from where its text is drawn: the font atlas's pixels of the glyph, without
        the empty rows and columns that the atlas keeps around it */
    [[nodiscard]] static ImVec2 GetVisibleMiddle(const ImFontGlyph& Glyph)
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
                    FirstRow = FMath::Min(FirstRow, Y);
                    LastRow = FMath::Max(LastRow, Y);
                    FirstColumn = FMath::Min(FirstColumn, X);
                    LastColumn = FMath::Max(LastColumn, X);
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

    /** Draws the one-character Text with its visible shape centered on Center, on whole pixels */
    static void DrawCentered(ImDrawList& DrawList, ImVec2 Center, FStringView Text, ImU32 Color)
    {
        const ImFontGlyph* const Glyph = ImGui::GetFontBaked()->FindGlyph(GetFirst(Text));
        const ImVec2 Middle = Glyph != nullptr ? GetVisibleMiddle(*Glyph) : ImVec2(ImGui::GetFontSize() * 0.5f, ImGui::GetFontSize() * 0.5f);
        const ImVec2 Position(FMath::Round(Center.x - Middle.x), FMath::Round(Center.y - Middle.y));
        DrawList.AddText(Position, Color, FUIImGui::Begin(Text), FUIImGui::End(Text));
    }
};

// Colors and sizes that several widgets share
class SUIDraw final
{
public: // Functions
    SUIDraw() = delete;

    /** The key that Name names in a shortcut, such as "K", "7", "F2", "Del" or "Esc", or ImGuiKey_None */
    [[nodiscard]] static ImGuiKey FindKey(FStringView Name)
    {
        if (Name.Len() == 1 && Name[0] >= 'A' && Name[0] <= 'Z')
        {
            return static_cast<ImGuiKey>(ImGuiKey_A + (Name[0] - 'A'));
        }
        if (Name.Len() == 1 && Name[0] >= '0' && Name[0] <= '9')
        {
            return static_cast<ImGuiKey>(ImGuiKey_0 + (Name[0] - '0'));
        }
        if (Name.Len() >= 2 && Name[0] == 'F')
        {
            const TOptional<int64> Number = Name.Mid(1).ToInt64();
            if (Number.IsSet() && Number.GetValue() >= 1 && Number.GetValue() <= 12)
            {
                return static_cast<ImGuiKey>(ImGuiKey_F1 + static_cast<int32>(Number.GetValue()) - 1);
            }
        }
        struct FNamedKey
        {
            const char* Name;
            ImGuiKey Key;
        };
        static constexpr FNamedKey NamedKeys[] = {
            {"Del", ImGuiKey_Delete},
            {"Delete", ImGuiKey_Delete},
            {"Esc", ImGuiKey_Escape},
            {"Escape", ImGuiKey_Escape},
            {"Enter", ImGuiKey_Enter},
            {"Space", ImGuiKey_Space},
            {"Tab", ImGuiKey_Tab},
            {"Backspace", ImGuiKey_Backspace},
            {"Insert", ImGuiKey_Insert},
            {"Home", ImGuiKey_Home},
            {"End", ImGuiKey_End},
            {"PageUp", ImGuiKey_PageUp},
            {"PageDown", ImGuiKey_PageDown},
            {"Up", ImGuiKey_UpArrow},
            {"Down", ImGuiKey_DownArrow},
            {"Left", ImGuiKey_LeftArrow},
            {"Right", ImGuiKey_RightArrow},
        };
        for (const FNamedKey& Named : NamedKeys)
        {
            if (Name == Named.Name)
            {
                return Named.Key;
            }
        }
        return ImGuiKey_None;
    }

    /** The background color of a surface */
    [[nodiscard]] static FColor SurfaceColor(const FUIColors& Colors, EUISurface Surface)
    {
        switch (Surface)
        {
        case EUISurface::Chrome: return Colors.Chrome;
        case EUISurface::Base:   return Colors.Base;
        case EUISurface::Panel:  return Colors.Panel;
        case EUISurface::Raised: return Colors.Raised;
        case EUISurface::Field:  return Colors.Field;
        }
        return Colors.Panel;
    }

    /** Draws a chip: Text in small semibold type on a filled box. A Rounding of 0.5 or less is a share of the height; more is pixels */
    static void Chip(FStringView Text, const FUIChipColors& Colors, float Rounding)
    {
        const SUIFontScope Scope(EUIFont::Section);
        const ImVec2 TextSize = ImGui::CalcTextSize(FUIImGui::Begin(Text), FUIImGui::End(Text));
        const ImVec2 Padding(SUI::Scaled(7.0f), SUI::Scaled(2.0f));
        const ImVec2 Size(TextSize.x + Padding.x * 2.0f, TextSize.y + Padding.y * 2.0f);

        // Chips sit on the text line of the widgets beside them
        const ImVec2 Min(ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y + FMath::Max(0.0f, (ImGui::GetFrameHeight() - Size.y) * 0.5f));
        const ImVec2 Max(Min.x + Size.x, Min.y + Size.y);
        ImDrawList* const DrawList = ImGui::GetWindowDrawList();
        DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(Colors.Background), Rounding <= 0.5f ? Size.y * Rounding : Rounding);
        DrawList->AddText(ImVec2(Min.x + Padding.x, Min.y + Padding.y), FUIImGui::ToU32(Colors.Text), FUIImGui::Begin(Text), FUIImGui::End(Text));
        ImGui::Dummy(ImVec2(Size.x, FMath::Max(Size.y, ImGui::GetFrameHeight())));
    }

    /** What a menu row shows in its mark column */
    enum class EMenuMark : uint8
    {
        None,
        Check, // An open panel, or an option that is on
        Dot,   // The current choice among several, such as the layout
    };

    /** Draws a menu row: an accent mark column, the title, and a quiet note on the right. Returns true when it is chosen */
    [[nodiscard]] static bool MenuRow(FStringView Id, EMenuMark Mark, FStringView Title, FStringView Note, bool bEnabled, EUITone Tone = EUITone::Normal)
    {
        const FUIStyle& Style = SUI::GetStyle();
        const float Pitch = SUI::Scaled(Style.Metrics.RowHeight + 2.0f);
        const float Height = Pitch - ImGui::GetStyle().ItemSpacing.y;
        const float MarkWidth = SUI::Scaled(12.0f);
        const float Gap = SUI::Scaled(8.0f);
        const float TitleWidth = ImGui::CalcTextSize(FUIImGui::Begin(Title), FUIImGui::End(Title)).x;
        float NoteWidth = 0.0f;
        if (!Note.IsEmpty())
        {
            const SUIFontScope Scope(EUIFont::Small);
            NoteWidth = ImGui::CalcTextSize(FUIImGui::Begin(Note), FUIImGui::End(Note)).x;
        }

        // The row is as wide as its parts, so the menu grows to fit, and its highlight fills the menu
        const ImVec2 Start = ImGui::GetCursorScreenPos();
        const float Right = Start.x + FMath::Max(ImGui::GetContentRegionAvail().x, MarkWidth + Gap + TitleWidth);
        const float Width = MarkWidth + Gap + TitleWidth + (Note.IsEmpty() ? 0.0f : Gap * 3.0f + NoteWidth);
        ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
        const ImGuiSelectableFlags Flags = static_cast<ImGuiSelectableFlags>(ImGuiSelectableFlags_SpanAvailWidth) | (bEnabled ? ImGuiSelectableFlags_None : ImGuiSelectableFlags_Disabled);
        const bool bChosen = ImGui::Selectable("##Row", false, Flags, ImVec2(Width, Height));
        ImGui::PopID();

        ImDrawList* const DrawList = ImGui::GetWindowDrawList();
        const float Middle = Start.y + Height * 0.5f;
        const ImU32 AccentColor = FUIImGui::ToU32(bEnabled ? Style.Colors.Accent : Style.Colors.TextFaint);
        if (Mark == EMenuMark::Check)
        {
            const FString Glyph = SUI::IconText(EUIIcon::Check);
            const ImVec2 GlyphSize = ImGui::CalcTextSize(Glyph.GetCStr());
            DrawList->AddText(ImVec2(Start.x + (MarkWidth - GlyphSize.x) * 0.5f, Middle - GlyphSize.y * 0.5f), AccentColor, Glyph.GetCStr());
        }
        else if (Mark == EMenuMark::Dot)
        {
            DrawList->AddCircleFilled(ImVec2(Start.x + MarkWidth * 0.5f, Middle), SUI::Scaled(3.0f), AccentColor);
        }
        const float TextTop = Middle - ImGui::GetTextLineHeight() * 0.5f;
        DrawList->AddText(ImVec2(Start.x + MarkWidth + Gap, TextTop), FUIImGui::ToU32(bEnabled ? FUIStyles::GetToneColor(Style, Tone) : Style.Colors.TextFaint), FUIImGui::Begin(Title), FUIImGui::End(Title));
        if (!Note.IsEmpty())
        {
            const SUIFontScope Scope(EUIFont::Small);
            DrawList->AddText(ImVec2(Right - NoteWidth, Middle - ImGui::GetTextLineHeight() * 0.5f), FUIImGui::ToU32(Style.Colors.TextQuiet), FUIImGui::Begin(Note), FUIImGui::End(Note));
        }
        return bChosen;
    }

    /** Draws a group label in a menu: small capitals, always shown */
    static void MenuSection(FStringView Text)
    {
        ImGui::Dummy(ImVec2(0.0f, SUI::Scaled(2.0f)));

        SUI::SectionLabel(Text);
    }

    /** Draws Text with the given color, without a new line */
    static void ColoredText(FStringView Text, FColor Color)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(Color));
        ImGui::TextUnformatted(FUIImGui::Begin(Text), FUIImGui::End(Text));
        ImGui::PopStyleColor();
    }

    /** The icon that goes with a message of Tone */
    [[nodiscard]] static EUIIcon MessageIcon(EUITone Tone)
    {
        switch (Tone)
        {
        case EUITone::Error:   return EUIIcon::Error;
        case EUITone::Warning: return EUIIcon::Warning;
        case EUITone::Ok:      return EUIIcon::Success;
        default:               return EUIIcon::Info;
        }
    }
};

// Text

void SUI::Text(FStringView Text, EUITone Tone)
{
    SUIDraw::ColoredText(Text, FUIStyles::GetToneColor(GetStyle(), Tone));
}

void SUI::TextWrapped(FStringView Text, EUITone Tone)
{
    ImGui::PushTextWrapPos(0.0f);
    SUIDraw::ColoredText(Text, FUIStyles::GetToneColor(GetStyle(), Tone));
    ImGui::PopTextWrapPos();
}

void SUI::TextMono(FStringView Text, EUITone Tone)
{
    TextInFont(Text, EUIFont::Mono, Tone);
}

void SUI::TextInFont(FStringView Text, EUIFont Font, EUITone Tone)
{
    // On a line aligned to fields, text in another size keeps the line's middle; the next item on the line keeps the line's own
    const float LineFontSize = ImGui::GetFontSize();
    const SUIFontScope Scope(Font);
    ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    const float LineOffset = Window->DC.CurrLineTextBaseOffset;
    if (LineOffset > 0.0f)
    {
        Window->DC.CurrLineTextBaseOffset = LineOffset + (LineFontSize - ImGui::GetFontSize()) * 0.5f;
    }
    SUIDraw::ColoredText(Text, FUIStyles::GetToneColor(GetStyle(), Tone));
    if (LineOffset > 0.0f)
    {
        Window->DC.PrevLineTextBaseOffset = LineOffset;
    }
}

void SUI::Title(FStringView Text)
{
    TextInFont(Text, EUIFont::Title);
}

void SUI::Heading(FStringView Text)
{
    TextInFont(Text, EUIFont::Strong);
}

void SUI::AlignMiddle(float Height)
{
    // The top of the space and how tall it is, then the widget's top on a whole pixel in its middle
    ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    float Top = Window->DC.CursorPos.y;
    float Space = ImGui::GetFrameHeight();
    if (Window->DC.MenuBarAppending)
    {
        const ImRect Bar = Window->MenuBarRect();
        Top = Bar.Min.y;
        Space = Bar.GetHeight();
    }
    else if (const ImGuiTable* const Table = ImGui::GetCurrentTable())
    {
        Top = Table->RowPosY1;
        Space = Table->RowMinHeight;
    }
    const float WidgetTop = Top + FMath::Max(0.0f, FMath::Round((Space - Height) * 0.5f));
    ImGui::SetCursorScreenPos(ImVec2(Window->DC.CursorPos.x, WidgetTop));

    // On the same line, the line itself moves too, so what is measured after it, such as a group's frame, matches;
    // text on it sits as a field's label does
    if (Window->DC.IsSameLine)
    {
        Window->DC.CursorPosPrevLine.y = WidgetTop;
    }
    Window->DC.CurrLineTextBaseOffset = ImGui::GetStyle().FramePadding.y;
    Window->DC.PrevLineTextBaseOffset = ImGui::GetStyle().FramePadding.y;
}

void SUI::BeginMiddle(FStringView Id)
{
    // The height the stack had last frame places it; its text starts at its top, as plain lines do
    const float Height = ImGui::GetStateStorage()->GetFloat(ImGui::GetID(FUIImGui::Begin(Id), FUIImGui::End(Id)), 0.0f);
    if (Height > 0.0f)
    {
        AlignMiddle(Height);
    }
    ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset = 0.0f;
    ImGui::BeginGroup();
}

void SUI::EndMiddle(FStringView Id)
{
    ImGui::EndGroup();
    ImGui::GetStateStorage()->SetFloat(ImGui::GetID(FUIImGui::Begin(Id), FUIImGui::End(Id)), ImGui::GetItemRectSize().y);
}

void SUI::AlignRight(float Width)
{
    // A window that sizes itself to its content, such as a dialog, aligns to the content drawn before this line, never to
    // its own last size: a width measured a little short would otherwise widen the window again every frame
    const ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    const bool bSizesItself = (Window->Flags & ImGuiWindowFlags_AlwaysAutoResize) != 0;
    const float Free = (bSizesItself ? Window->DC.CursorMaxPos.x - Window->DC.CursorPos.x : ImGui::GetContentRegionAvail().x) - Width;
    if (Free > 0.0f)
    {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + Free);
    }
}

void SUI::AlignCenter(float Width)
{
    const float Free = ImGui::GetContentRegionAvail().x - Width;
    if (Free > 0.0f)
    {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + Free * 0.5f);
    }
}

void SUI::BeginFramedGroup()
{
    // The widgets draw on the upper channel, so the frame can go under them when they are measured
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->ChannelsSplit(2);
    DrawList->ChannelsSetCurrent(1);
    ImGui::BeginGroup();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + Scaled(2.0f));
}

void SUI::EndFramedGroup(FColor Fill, FColor Border)
{
    ImGui::SameLine(0.0f, Scaled(2.0f));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
    ImGui::EndGroup();
    const ImVec2 Min = ImGui::GetItemRectMin();
    const ImVec2 Max = ImGui::GetItemRectMax();
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->ChannelsSetCurrent(0);
    DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(Fill), Scaled(4.0f));
    DrawList->AddRect(Min, Max, FUIImGui::ToU32(Border), Scaled(4.0f));
    DrawList->ChannelsMerge();
}

void SUI::AlignToFields()
{
    ImGui::AlignTextToFramePadding();
}

void SUI::TextClipped(FStringView Text, float Width, EUITone Tone)
{
    if (ImGui::CalcTextSize(FUIImGui::Begin(Text), FUIImGui::End(Text)).x <= Width)
    {
        SUI::Text(Text, Tone);
        return;
    }

    // Drop whole characters from the end until the text and the ellipsis fit
    static constexpr FStringView Ellipsis = "\xE2\x80\xA6";
    const float EllipsisWidth = ImGui::CalcTextSize(FUIImGui::Begin(Ellipsis), FUIImGui::End(Ellipsis)).x;
    int32 Length = Text.Len();
    while (Length > 0)
    {
        --Length;
        while (Length > 0 && (static_cast<uint8>(Text[Length]) & 0xC0) == 0x80)
        {
            --Length;
        }
        const FStringView Part = Text.Left(Length);
        if (ImGui::CalcTextSize(FUIImGui::Begin(Part), FUIImGui::End(Part)).x + EllipsisWidth <= Width)
        {
            break;
        }
    }
    SUI::Text(FString::Format("{}{}", Text.Left(Length), Ellipsis), Tone);
    SUI::Tooltip(Text);
}

void SUI::Indent(float Width)
{
    // ImGui reads a width of 0 as its default indent, so no width means no indent here
    if (Width > 0.0f)
    {
        ImGui::Indent(Scaled(Width));
    }
}

void SUI::Unindent(float Width)
{
    if (Width > 0.0f)
    {
        ImGui::Unindent(Scaled(Width));
    }
}

void SUI::SectionLabel(FStringView Text)
{
    TextInFont(FString(Text).ToUpper(), EUIFont::Section, EUITone::Faint);
}

void SUI::Icon(EUIIcon Icon, EUITone Tone)
{
    // A square as wide as the icon and as tall as the line, with the icon's own shape in its middle
    const FString Glyph = IconText(Icon);
    ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    const ImVec2 Start(Window->DC.CursorPos.x, Window->DC.CursorPos.y + Window->DC.CurrLineTextBaseOffset);
    const ImVec2 Size = ImGui::CalcTextSize(Glyph.GetCStr());
    ImGui::ItemSize(Size, 0.0f);
    if (!ImGui::ItemAdd(ImRect(Start, ImVec2(Start.x + Size.x, Start.y + Size.y)), 0))
    {
        return;
    }
    FUIGlyphs::DrawCentered(*Window->DrawList, ImVec2(Start.x + Size.x * 0.5f, Start.y + ImGui::GetFontSize() * 0.5f), Glyph, ImGui::GetColorU32(FUIImGui::ToVec4(FUIStyles::GetToneColor(GetStyle(), Tone))));
}

void SUI::Message(EUITone Tone, FStringView Text)
{
    const FColor Color = FUIStyles::GetToneColor(GetStyle(), Tone);
    SUIDraw::ColoredText(IconText(SUIDraw::MessageIcon(Tone)), Color);
    ImGui::SameLine(0.0f, Scaled(6.0f));
    ImGui::PushTextWrapPos(0.0f);
    SUIDraw::ColoredText(Text, Tone == EUITone::Normal ? Color : FColor::Lerp(Color, GetStyle().Colors.Text, 0.35f));
    ImGui::PopTextWrapPos();
}

void SUI::Badge(FStringView Text, EUITone Tone)
{
    // A status pill: the designed fill and text of its tone, fully rounded
    SUIDraw::Chip(Text, FUIStyles::GetChipColors(GetStyle(), Tone), 0.5f);
}

void SUI::Image(uint64 TextureId, FVector2 Size)
{
    ImGui::Image(ImTextureRef(static_cast<ImTextureID>(TextureId)), FUIImGui::ToVec2(Size));
}

void SUI::Swatch(FColor Color)
{
    // Centered on the text of the line, which may sit lower when the line holds framed widgets
    const float Size = Scaled(8.0f);
    const ImVec2 Start = ImGui::GetCursorScreenPos();
    const float Top = Start.y + ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset + (ImGui::GetTextLineHeight() - Size) * 0.5f;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(Start.x, Top), ImVec2(Start.x + Size, Top + Size), FUIImGui::ToU32(Color), Scaled(2.0f));
    ImGui::Dummy(ImVec2(Size, ImGui::GetTextLineHeight()));
}

void SUI::Dot(FColor Color)
{
    const float Size = Scaled(7.0f);
    const ImVec2 Start = ImGui::GetCursorScreenPos();
    const float Middle = Start.y + ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset + ImGui::GetTextLineHeight() * 0.5f;
    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(Start.x + Size * 0.5f, Middle), Size * 0.5f, FUIImGui::ToU32(Color));
    ImGui::Dummy(ImVec2(Size, ImGui::GetTextLineHeight()));
}

void SUI::TagOnLastItem(FStringView Text, EUITone Tone)
{
    const FUIChipColors Chip = FUIStyles::GetChipColors(GetStyle(), Tone);
    const SUIFontScope Scope(EUIFont::Section);
    const ImVec2 TextSize = ImGui::CalcTextSize(FUIImGui::Begin(Text), FUIImGui::End(Text));
    const ImVec2 Padding(Scaled(5.0f), Scaled(1.0f));
    const ImVec2 ItemMin = ImGui::GetItemRectMin();
    const ImVec2 ItemMax = ImGui::GetItemRectMax();
    const ImVec2 Max(ItemMax.x - Scaled(8.0f), (ItemMin.y + ItemMax.y + TextSize.y) * 0.5f + Padding.y);
    const ImVec2 Min(Max.x - TextSize.x - Padding.x * 2.0f, Max.y - TextSize.y - Padding.y * 2.0f);
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(Chip.Background), Scaled(3.0f));
    DrawList->AddText(ImVec2(Min.x + Padding.x, Min.y + Padding.y), FUIImGui::ToU32(Chip.Text), FUIImGui::Begin(Text), FUIImGui::End(Text));
}

bool SUI::ToggleChip(FStringView Id, FStringView Label, FColor Color, bool bOn)
{
    // A rounded box on the line of the widgets beside it, the label in the middle
    const ImVec2 TextSize = ImGui::CalcTextSize(FUIImGui::Begin(Label), FUIImGui::End(Label));
    const ImVec2 Padding(Scaled(9.0f), Scaled(2.0f));
    const float Height = FMath::Min(ImGui::GetFrameHeight(), TextSize.y + Padding.y * 2.0f + Scaled(4.0f));
    const ImVec2 Size(TextSize.x + Padding.x * 2.0f, Height);
    const ImVec2 Min(ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y + FMath::Max(0.0f, (ImGui::GetFrameHeight() - Size.y) * 0.5f));
    const ImVec2 Max(Min.x + Size.x, Min.y + Size.y);
    const FString ButtonId = FString::Format("##Chip.{}", Id);
    const bool bClicked = ImGui::InvisibleButton(ButtonId.GetCStr(), ImVec2(Size.x, FMath::Max(Size.y, ImGui::GetFrameHeight())));
    const bool bHovered = ImGui::IsItemHovered();

    // Off: the color's border and text, a faint fill under the mouse; on: filled with the color, dark text
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    const float Rounding = Size.y * 0.5f;
    if (bOn)
    {
        DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(bHovered ? Color.WithAlpha(230) : Color), Rounding);
    }
    else
    {
        if (bHovered)
        {
            DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(Color.WithAlpha(40)), Rounding);
        }
        DrawList->AddRect(Min, Max, FUIImGui::ToU32(Color.WithAlpha(bHovered ? 255 : 170)), Rounding, 0, 1.0f);
    }
    const FColor TextColor = bOn ? GetStyle().Colors.Base : Color;
    DrawList->AddText(ImVec2(Min.x + Padding.x, Min.y + (Size.y - TextSize.y) * 0.5f), FUIImGui::ToU32(TextColor), FUIImGui::Begin(Label), FUIImGui::End(Label));
    return bClicked;
}

void SUI::Tag(FStringView Text, EUITone Tone)
{
    SUIDraw::Chip(Text, FUIStyles::GetChipColors(GetStyle(), Tone), Scaled(3.0f));
}

void SUI::InitialsTile(FStringView Initials, FColor Color, float Size)
{
    const float Pixels = Scaled(Size);
    const ImVec2 Min = ImGui::GetCursorScreenPos();
    const ImVec2 Max(Min.x + Pixels, Min.y + Pixels);
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(Color), Scaled(4.0f));

    const SUIFontScope Scope(EUIFont::Strong);
    const ImVec2 TextSize = ImGui::CalcTextSize(FUIImGui::Begin(Initials), FUIImGui::End(Initials));
    const ImVec2 TextPosition(Min.x + (Pixels - TextSize.x) * 0.5f, Min.y + (Pixels - TextSize.y) * 0.5f);
    DrawList->AddText(TextPosition, FUIImGui::ToU32(GetStyle().Colors.Text), FUIImGui::Begin(Initials), FUIImGui::End(Initials));
    ImGui::Dummy(ImVec2(Pixels, Pixels));
}

bool SUI::Card(FStringView Id, FStringView Title, FStringView Description, bool bSelected, float Width)
{
    const FUIColors& Colors = GetStyle().Colors;
    const ImVec2 Padding(Scaled(10.0f), Scaled(8.0f));
    const float CardWidth = Width > 0.0f ? Width : ImGui::GetContentRegionAvail().x;
    const float TextWidth = CardWidth - Padding.x * 2.0f;

    float TitleHeight = 0.0f;
    {
        const SUIFontScope Scope(EUIFont::Strong);
        TitleHeight = ImGui::GetTextLineHeight();
    }
    const float DescriptionHeight = ImGui::CalcTextSize(FUIImGui::Begin(Description), FUIImGui::End(Description), false, TextWidth).y;
    const ImVec2 Size(CardWidth, Padding.y * 2.0f + TitleHeight + Scaled(3.0f) + DescriptionHeight);

    const ImVec2 Min = ImGui::GetCursorScreenPos();
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    const bool bClicked = ImGui::InvisibleButton("##Card", Size);
    ImGui::PopID();
    const bool bHovered = ImGui::IsItemHovered();

    const ImVec2 Max(Min.x + Size.x, Min.y + Size.y);
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    const float Rounding = Scaled(5.0f);
    DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(bSelected ? Colors.Accent.WithAlpha(26) : (bHovered ? Colors.Raised : Colors.Panel)), Rounding);
    DrawList->AddRect(Min, Max, FUIImGui::ToU32(bSelected ? Colors.Accent : Colors.Line), Rounding, ImDrawFlags_None, bSelected ? Scaled(1.5f) : 1.0f);
    {
        const SUIFontScope Scope(EUIFont::Strong);
        DrawList->AddText(ImVec2(Min.x + Padding.x, Min.y + Padding.y), FUIImGui::ToU32(Colors.Text), FUIImGui::Begin(Title), FUIImGui::End(Title));
    }
    DrawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(Min.x + Padding.x, Min.y + Padding.y + TitleHeight + Scaled(3.0f)), FUIImGui::ToU32(Colors.TextMuted),
        FUIImGui::Begin(Description), FUIImGui::End(Description), TextWidth);
    return bClicked;
}

// Buttons

bool SUI::Button(FStringView Label, EUIButton Kind, EUIIcon Icon)
{
    const FString Text = Icon == EUIIcon::None ? FString(Label) : FString::Format("{}  {}", IconText(Icon), Label);
    return StyledButton(Text, Kind, FVector2::Zero());
}

bool SUI::ToolButton(FStringView Label, EUIIcon Icon, EUITone Tone, float MinWidth)
{
    const FString Text = Label.IsEmpty() ? FString::Format("{}##{}", IconText(Icon), static_cast<int32>(Icon)) : FString::Format("{}  {}", IconText(Icon), Label);
    const FUIColors& Colors = GetStyle().Colors;
    const FColor TextColor = Tone == EUITone::Normal ? Colors.TextCode : FUIStyles::GetToneColor(GetStyle(), Tone);
    ImGui::PushStyleColor(ImGuiCol_Button, FUIImGui::ToVec4(FColor::Transparent()));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, FUIImGui::ToVec4(Colors.Hover));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, FUIImGui::ToVec4(Colors.ControlActive));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(FColor::Transparent()));
    ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(TextColor));
    const SUIFontScope Scope(Label.IsEmpty() ? EUIFont::Text : EUIFont::Strong);
    const float Width = FMath::Max(MinWidth, ImGui::CalcTextSize(Text.GetCStr(), nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.0f);
    const bool bPressed = ImGui::Button(Text.GetCStr(), ImVec2(Width, 0.0f));
    ImGui::PopStyleColor(5);
    return bPressed;
}

bool SUI::WideButton(FStringView Label, EUIButton Kind, EUIIcon Icon, float Reserve)
{
    const FString Text = Icon == EUIIcon::None ? FString(Label) : FString::Format("{}  {}", IconText(Icon), Label);
    return StyledButton(Text, Kind, FVector2{Reserve > 0.0f ? ImGui::GetContentRegionAvail().x - Reserve : -FLT_MIN, 0.0f});
}

bool SUI::IconButton(EUIIcon Icon, FStringView Tooltip, EUIButton Kind)
{
    // The icon's own shape sits in the middle of the square, whatever room the font leaves around it
    const float Size = ImGui::GetFrameHeight();
    const bool bPressed = StyledButton(FString::Format("##{}", Tooltip), Kind, FVector2{Size, Size});
    const ImVec2 Min = ImGui::GetItemRectMin();
    const ImVec2 Max = ImGui::GetItemRectMax();
    FUIGlyphs::DrawCentered(*ImGui::GetWindowDrawList(), ImVec2((Min.x + Max.x) * 0.5f, (Min.y + Max.y) * 0.5f), IconText(Icon), ImGui::GetColorU32(FUIImGui::ToVec4(GetButtonColors(Kind).Text)));
    SUI::Tooltip(Tooltip);
    return bPressed;
}

bool SUI::NavItem(EUIIcon Icon, FStringView Label, bool bSelected)
{
    const FUIColors& Colors = GetStyle().Colors;
    ImGui::PushStyleColor(ImGuiCol_Header, FUIImGui::ToVec4(Colors.Accent.WithAlpha(41)));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, FUIImGui::ToVec4(Colors.Hover));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, FUIImGui::ToVec4(Colors.Accent.WithAlpha(60)));
    ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(bSelected ? Colors.Text : Colors.TextMuted));
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));
    const FString Text = FString::Format("{}   {}", IconText(Icon), Label);
    const bool bPressed = ImGui::Selectable(Text.GetCStr(), bSelected, ImGuiSelectableFlags_None, ImVec2(0.0f, Scaled(GetStyle().Metrics.RowHeight + 4.0f)));
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(4);
    return bPressed;
}

FUIButtonColors SUI::GetButtonColors(EUIButton Kind)
{
    const FUIColors& Colors = GetStyle().Colors;
    FColor Fill = Colors.Control;
    FColor Hovered = FColor::Lerp(Colors.Control, FColor::White(), 0.06f);
    FColor Pressed = Colors.ControlActive;
    FColor Border = Colors.ControlLine;
    FColor TextColor = Colors.Text;
    switch (Kind)
    {
    case EUIButton::Primary:
        Fill = Colors.Accent;
        Hovered = FColor::Lerp(Colors.Accent, FColor::White(), 0.12f);
        Pressed = FColor::Lerp(Colors.Accent, FColor::Black(), 0.12f);
        Border = Colors.Accent;
        TextColor = Colors.OnAccent;
        break;
    case EUIButton::Secondary:
        break;
    case EUIButton::Ghost:
        Fill = FColor::Transparent();
        Hovered = Colors.Hover;
        Border = FColor::Transparent();
        TextColor = Colors.TextCode;
        break;
    case EUIButton::Outline:
        Fill = FColor::Transparent();
        Hovered = Colors.Hover;
        Border = Colors.Line;
        TextColor = Colors.TextCode;
        break;
    case EUIButton::Alert:
        Fill = FColor::Transparent();
        Hovered = Colors.ChipError;
        Border = Colors.DangerLine;
        TextColor = Colors.ChipErrorText;
        break;
    case EUIButton::Danger:
        Fill = Colors.ChipError;
        Hovered = FColor::Lerp(Colors.ChipError, FColor::White(), 0.06f);
        Pressed = FColor::Lerp(Colors.ChipError, FColor::Black(), 0.12f);
        Border = Colors.DangerLine;
        TextColor = Colors.ChipErrorText;
        break;
    }
    return {.Fill = Fill, .Hovered = Hovered, .Pressed = Pressed, .Border = Border, .Text = TextColor};
}

bool SUI::StyledButton(FStringView Label, EUIButton Kind, FVector2 Size)
{
    const FUIButtonColors Colors = GetButtonColors(Kind);
    ImGui::PushStyleColor(ImGuiCol_Button, FUIImGui::ToVec4(Colors.Fill));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, FUIImGui::ToVec4(Colors.Hovered));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, FUIImGui::ToVec4(Colors.Pressed));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Colors.Border));
    ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(Colors.Text));
    const FString Text(Label);
    const bool bPressed = ImGui::Button(Text.GetCStr(), FUIImGui::ToVec2(Size));
    ImGui::PopStyleColor(5);
    return bPressed;
}

// Fields

bool SUI::Checkbox(FStringView Label, bool& bValue)
{
    const FString Text(Label);
    return ImGui::Checkbox(Text.GetCStr(), &bValue);
}

bool SUI::Switch(FStringView Label, bool& bValue)
{
    const FUIColors& Colors = GetStyle().Colors;
    const ImVec2 TrackSize(Scaled(28.0f), Scaled(16.0f));
    const ImVec2 Min = ImGui::GetCursorScreenPos();
    const float Top = Min.y + (ImGui::GetFrameHeight() - TrackSize.y) * 0.5f;

    ImGui::PushID(FUIImGui::Begin(Label), FUIImGui::End(Label));
    const bool bPressed = ImGui::InvisibleButton("##Switch", ImVec2(TrackSize.x, ImGui::GetFrameHeight()));
    ImGui::PopID();
    if (bPressed)
    {
        bValue = !bValue;
    }

    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    const FColor Track = bValue ? Colors.Accent : (ImGui::IsItemHovered() ? Colors.TextFaint : Colors.ControlLine);
    DrawList->AddRectFilled(ImVec2(Min.x, Top), ImVec2(Min.x + TrackSize.x, Top + TrackSize.y), FUIImGui::ToU32(Track), TrackSize.y * 0.5f);
    const float KnobRadius = TrackSize.y * 0.5f - Scaled(2.0f);
    const float KnobX = bValue ? Min.x + TrackSize.x - TrackSize.y * 0.5f : Min.x + TrackSize.y * 0.5f;
    DrawList->AddCircleFilled(ImVec2(KnobX, Top + TrackSize.y * 0.5f), KnobRadius, FUIImGui::ToU32(bValue ? Colors.OnAccent : Colors.Text));

    ImGui::SameLine(0.0f, Scaled(8.0f));
    ImGui::AlignTextToFramePadding();
    Text(Label);
    return bPressed;
}

float SUI::GetSegmentedWidth(TArrayView<const FStringView> Options)
{
    const float Inset = Scaled(1.0f);
    float Width = Inset;
    for (const FStringView Option : Options)
    {
        Width += ImGui::CalcTextSize(FUIImGui::Begin(Option), FUIImGui::End(Option)).x + ImGui::GetStyle().FramePadding.x * 2.0f + Inset;
    }
    return Width;
}

bool SUI::Segmented(FStringView Id, TArrayView<const FStringView> Options, int32& Selected, TArrayView<const FStringView> Tooltips, float Width)
{
    const FUIColors& Colors = GetStyle().Colors;
    const ImGuiStyle& Style = ImGui::GetStyle();
    const float Inset = Scaled(1.0f);

    // With a width, the options share it equally; without, each fits its label
    const float FitWidth = GetSegmentedWidth(Options);
    const float TotalWidth = Width > 0.0f ? Width : FitWidth;
    const float SharedWidth = (TotalWidth - Inset * static_cast<float>(Options.Num() + 1)) / static_cast<float>(FMath::Max(Options.Num(), 1));
    const ImVec2 Min = ImGui::GetCursorScreenPos();
    const float Height = ImGui::GetFrameHeight();
    ImGui::GetWindowDrawList()->AddRectFilled(Min, ImVec2(Min.x + TotalWidth, Min.y + Height), FUIImGui::ToU32(Colors.Field), Style.FrameRounding);

    bool bChanged = false;
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Inset, 0.0f));
    ImGui::SetCursorScreenPos(ImVec2(Min.x + Inset, Min.y + Inset));
    for (int32 Index = 0; Index < Options.Num(); ++Index)
    {
        const bool bOn = Index == Selected;
        ImGui::PushStyleColor(ImGuiCol_Button, FUIImGui::ToVec4(bOn ? Colors.ControlActive : FColor::Transparent()));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, FUIImGui::ToVec4(bOn ? Colors.ControlActive : Colors.Hover));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, FUIImGui::ToVec4(Colors.ControlActive));
        ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(bOn ? Colors.Text : Colors.TextMuted));
        ImGui::PushID(Index);
        const FString Label(Options[Index]);
        const ImVec2 ButtonSize(Width > 0.0f ? SharedWidth : ImGui::CalcTextSize(Label.GetCStr()).x + Style.FramePadding.x * 2.0f, Height - Inset * 2.0f);
        if (ImGui::Button(Label.GetCStr(), ButtonSize) && !bOn)
        {
            Selected = Index;
            bChanged = true;
        }
        if (Tooltips.IsValidIndex(Index))
        {
            SUI::Tooltip(Tooltips[Index]);
        }
        ImGui::PopID();
        ImGui::PopStyleColor(4);
        if (Index + 1 < Options.Num())
        {
            ImGui::SameLine();
        }
    }
    ImGui::PopStyleVar(2);
    ImGui::PopID();

    // Leave the cursor below the whole control, as for any other widget
    ImGui::SetCursorScreenPos(Min);
    ImGui::Dummy(ImVec2(TotalWidth, Height));
    return bChanged;
}

bool SUI::TextField(FStringView Id, FString& Value, FStringView Hint, EUIFont Font, EUITone Tone)
{
    TStaticArray<char, MaxTextFieldLength + 1> Buffer;
    const int32 Length = FMath::Min(Value.Len(), MaxTextFieldLength);
    std::memcpy(Buffer.GetData(), Value.GetCStr(), static_cast<size_t>(Length));
    Buffer[Length] = '\0';

    const SUIFontScope Scope(Font);
    const FString Label = FString::Format("##{}", Id);
    const FString HintText(Hint);
    // An error also colors the border, so the field that needs fixing stands out
    ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(Tone == EUITone::Normal ? GetStyle().Colors.Text : FUIStyles::GetToneColor(GetStyle(), Tone)));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Tone == EUITone::Error ? GetStyle().Colors.Error.WithAlpha(180) : GetStyle().Colors.Line));
    const bool bChanged = ImGui::InputTextWithHint(Label.GetCStr(), HintText.GetCStr(), Buffer.GetData(), static_cast<size_t>(Buffer.Num()));
    ImGui::PopStyleColor(2);
    if (bChanged)
    {
        Value = FString(FStringView(Buffer.GetData()));
    }
    return bChanged;
}

// Hands the keys of a command field to its owner, inside ImGui's text editing
class FUICommandFieldKeys final
{
public: // Functions
    FUICommandFieldKeys() = delete;

    /** Called by ImGui for Tab, Up and Down; replaces the text when the owner returns some */
    static int HandleKey(ImGuiInputTextCallbackData* Data)
    {
        const TFunction<TOptional<FString>(EUIFieldKey)>& OnKey = *static_cast<const TFunction<TOptional<FString>(EUIFieldKey)>*>(Data->UserData);
        EUIFieldKey Key = EUIFieldKey::Tab;
        if (Data->EventFlag == ImGuiInputTextFlags_CallbackHistory)
        {
            Key = Data->EventKey == ImGuiKey_UpArrow ? EUIFieldKey::Up : EUIFieldKey::Down;
        }
        if (const TOptional<FString> Text = OnKey(Key))
        {
            Data->DeleteChars(0, Data->BufTextLen);
            Data->InsertChars(0, Text->GetCStr());
        }
        return 0;
    }
};

EUIFieldEvent SUI::RenameField(FStringView Id, FString& Value, bool bFocus)
{
    TStaticArray<char, MaxTextFieldLength + 1> Buffer;
    const int32 Length = FMath::Min(Value.Len(), MaxTextFieldLength);
    std::memcpy(Buffer.GetData(), Value.GetCStr(), static_cast<size_t>(Length));
    Buffer[Length] = '\0';
    const FString Label = FString::Format("##{}", Id);
    if (bFocus)
    {
        ImGui::SetKeyboardFocusHere();
    }
    const bool bSubmitted = ImGui::InputText(Label.GetCStr(), Buffer.GetData(), static_cast<size_t>(Buffer.Num()), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    Value = FString(FStringView(Buffer.GetData()));
    if (ImGui::IsKeyPressed(ImGuiKey_Escape) && (ImGui::IsItemActive() || ImGui::IsItemDeactivated()))
    {
        return EUIFieldEvent::Cancelled;
    }
    return bSubmitted || ImGui::IsItemDeactivated() ? EUIFieldEvent::Submitted : EUIFieldEvent::None;
}

EUIFieldEvent SUI::CommandField(FStringView Id, FString& Value, FStringView Hint, bool bFocus, const TFunction<TOptional<FString>(EUIFieldKey)>& OnKey)
{
    TStaticArray<char, MaxTextFieldLength + 1> Buffer;
    const int32 Length = FMath::Min(Value.Len(), MaxTextFieldLength);
    std::memcpy(Buffer.GetData(), Value.GetCStr(), static_cast<size_t>(Length));
    Buffer[Length] = '\0';

    const SUIFontScope Scope(EUIFont::Mono);
    const FString Label = FString::Format("##{}", Id);
    const FString HintText(Hint);
    if (bFocus)
    {
        ImGui::SetKeyboardFocusHere();
    }
    const ImGuiInputTextFlags Flags = ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackHistory;

    // A command line has no frame: it sits on the surface it types into
    ImGui::PushStyleColor(ImGuiCol_FrameBg, FUIImGui::ToVec4(FColor::Transparent()));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, FUIImGui::ToVec4(FColor::Transparent()));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, FUIImGui::ToVec4(FColor::Transparent()));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    const bool bSubmitted = ImGui::InputTextWithHint(Label.GetCStr(), HintText.GetCStr(), Buffer.GetData(), static_cast<size_t>(Buffer.Num()), Flags,
        &FUICommandFieldKeys::HandleKey, const_cast<TFunction<TOptional<FString>(EUIFieldKey)>*>(&OnKey));
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(3);
    Value = FString(FStringView(Buffer.GetData()));
    if (bSubmitted)
    {
        return EUIFieldEvent::Submitted;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape) && (ImGui::IsItemActive() || ImGui::IsItemDeactivated()))
    {
        return EUIFieldEvent::Cancelled;
    }
    return EUIFieldEvent::None;
}

bool SUI::SearchBox(FStringView Id, FString& Text, FStringView Hint)
{
    const bool bHasText = !Text.IsEmpty();
    const float ClearWidth = bHasText ? ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x : 0.0f;
    ImGui::SetNextItemWidth(ImGui::CalcItemWidth() - ClearWidth);
    bool bChanged = TextField(Id, Text, FString::Format("{}  {}", IconText(EUIIcon::Search), Hint));
    if (bHasText)
    {
        ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
        ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
        if (IconButton(EUIIcon::Close, "Clear the search"))
        {
            Text.Clear();
            bChanged = true;
        }
        ImGui::PopID();
    }
    return bChanged;
}

bool SUI::DragInt(FStringView Id, int32& Value, int32 Min, int32 Max)
{
    const FString Label = FString::Format("##{}", Id);
    const bool bLimited = Min != INT32_MIN || Max != INT32_MAX;
    return ImGui::DragInt(Label.GetCStr(), &Value, 0.2f, Min, Max, "%d", bLimited ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None);
}

bool SUI::ColorField(FStringView Id, FColor& Value)
{
    const FString Label = FString::Format("##{}", Id);
    float Channels[4] = {Value.R / 255.0f, Value.G / 255.0f, Value.B / 255.0f, Value.A / 255.0f};
    if (!ImGui::ColorEdit4(Label.GetCStr(), Channels, ImGuiColorEditFlags_Uint8 | ImGuiColorEditFlags_AlphaBar))
    {
        return false;
    }
    const auto ToByte = [](float Channel)
    {
        return static_cast<uint8>(FMath::Clamp(FMath::Round(Channel * 255.0f), 0.0f, 255.0f));
    };
    Value = FColor{ToByte(Channels[0]), ToByte(Channels[1]), ToByte(Channels[2]), ToByte(Channels[3])};
    return true;
}

bool SUI::DragFloat(FStringView Id, float& Value, const FUIDragFloat& Options)
{
    const FString Label = FString::Format("##{}", Id);
    const FString Format = Options.Unit.IsEmpty()
        ? FString::Format("%.{}f", Options.Decimals)
        : FString::Format("%.{}f {}", Options.Decimals, Options.Unit);
    const bool bLimited = Options.Min > -3.0e38f || Options.Max < 3.0e38f;
    const bool bChanged = ImGui::DragFloat(Label.GetCStr(), &Value, Options.Speed, Options.Min, Options.Max, Format.GetCStr(), bLimited ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None);
    if (Options.Edge.A > 0)
    {
        const ImVec2 Min = ImGui::GetItemRectMin();
        const ImVec2 Max = ImGui::GetItemRectMax();
        ImGui::GetWindowDrawList()->AddRectFilled(Min, ImVec2(Min.x + Scaled(2.0f), Max.y), FUIImGui::ToU32(Options.Edge), ImGui::GetStyle().FrameRounding, ImDrawFlags_RoundCornersLeft);
    }
    return bChanged;
}

bool SUI::SliderFloat(FStringView Id, float& Value, float Min, float Max, int32 Decimals)
{
    const FString Label = FString::Format("##{}", Id);
    const FString Format = FString::Format("%.{}f", Decimals);
    return ImGui::SliderFloat(Label.GetCStr(), &Value, Min, Max, Format.GetCStr(), ImGuiSliderFlags_AlwaysClamp);
}

bool SUI::ColorHexField(FStringView Id, FColor& Value)
{
    // The swatch opens a picker; the text takes "#RRGGBB" or "#RRGGBBAA"
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    bool bChanged = false;
    const float Width = ImGui::CalcItemWidth();
    const float Swatch = ImGui::GetFrameHeight();
    float Channels[4] = {Value.R / 255.0f, Value.G / 255.0f, Value.B / 255.0f, Value.A / 255.0f};
    if (ImGui::ColorButton("##Swatch", ImVec4(Channels[0], Channels[1], Channels[2], Channels[3]), ImGuiColorEditFlags_AlphaPreviewHalf, ImVec2(Swatch, Swatch)))
    {
        ImGui::OpenPopup("##Picker");
    }
    if (ImGui::BeginPopup("##Picker"))
    {
        if (ImGui::ColorPicker4("##Wheel", Channels, ImGuiColorEditFlags_Uint8 | ImGuiColorEditFlags_AlphaBar))
        {
            const auto ToByte = [](float Channel)
            {
                return static_cast<uint8>(FMath::Clamp(FMath::Round(Channel * 255.0f), 0.0f, 255.0f));
            };
            Value = FColor{ToByte(Channels[0]), ToByte(Channels[1]), ToByte(Channels[2]), ToByte(Channels[3])};
            bChanged = true;
        }
        ImGui::EndPopup();
    }
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
    ImGui::SetNextItemWidth(FMath::Max(Width - Swatch - ImGui::GetStyle().ItemInnerSpacing.x, 1.0f));
    FString Text = FString::Format("#{:02X}{:02X}{:02X}{:02X}", Value.R, Value.G, Value.B, Value.A);
    if (TextField("Hex", Text, "", EUIFont::Mono))
    {
        const FStringView Typed = Text.View().TrimStartAndEnd();
        if (Typed.StartsWith("#") && (Typed.Len() == 7 || Typed.Len() == 9))
        {
            uint8 Bytes[4] = {0, 0, 0, 255};
            bool bValid = true;
            const auto Digit = [](char Character) -> int32
            {
                return Character >= '0' && Character <= '9' ? Character - '0' : (Character >= 'a' && Character <= 'f' ? Character - 'a' + 10 : (Character >= 'A' && Character <= 'F' ? Character - 'A' + 10 : -1));
            };
            for (int32 Index = 0; Index * 2 + 1 < Typed.Len(); ++Index)
            {
                const int32 High = Digit(Typed[1 + Index * 2]);
                const int32 Low = Digit(Typed[2 + Index * 2]);
                bValid = bValid && High >= 0 && Low >= 0;
                Bytes[Index] = static_cast<uint8>(FMath::Max(High, 0) * 16 + FMath::Max(Low, 0));
            }
            if (bValid)
            {
                Value = FColor{Bytes[0], Bytes[1], Bytes[2], Bytes[3]};
                bChanged = true;
            }
        }
    }
    ImGui::PopID();
    return bChanged;
}

void SUI::BeginRegion(FStringView Id, FVector2 Size, bool bBorder)
{
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(GetStyle().Colors.LineSoft));
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    ImGui::BeginChild("##Region", ImVec2(Size.X, Size.Y), bBorder ? ImGuiChildFlags_Borders : ImGuiChildFlags_None);
}

void SUI::EndRegion()
{
    ImGui::EndChild();
    ImGui::PopID();
    ImGui::PopStyleColor();
}

void SUI::SetNextWidth(float Width)
{
    ImGui::SetNextItemWidth(Width);
}

// Layout

void SUI::SameLine(float Spacing)
{
    ImGui::SameLine(0.0f, Spacing < 0.0f ? -1.0f : Scaled(Spacing));
}

void SUI::Space(float Height)
{
    ImGui::Dummy(ImVec2(0.0f, Scaled(Height < 0.0f ? GetStyle().Metrics.GroupSpacing : Height)));
}

void SUI::Separator()
{
    ImGui::Separator();
}

void SUI::BeginGroup()
{
    ImGui::BeginGroup();
}

void SUI::EndGroup()
{
    ImGui::EndGroup();
}

FVector2 SUI::GetAvailableSize()
{
    return FUIImGui::FromVec2(ImGui::GetContentRegionAvail());
}

float SUI::Scaled(float Size)
{
    return Size * MUIContext::Get().GetScale();
}

float SUI::MeasureText(FStringView Text)
{
    return ImGui::CalcTextSize(FUIImGui::Begin(Text), FUIImGui::End(Text)).x;
}

float SUI::MeasureText(FStringView Text, EUIFont Font)
{
    const SUIFontScope Scope(Font);
    return MeasureText(Text);
}

float SUI::GetLineHeight(EUIFont Font)
{
    const SUIFontScope Scope(Font);
    return ImGui::GetTextLineHeight();
}

FVector2 SUI::GetWorkPosition()
{
    return FUIImGui::FromVec2(ImGui::GetMainViewport()->WorkPos);
}

FVector2 SUI::GetWorkSize()
{
    return FUIImGui::FromVec2(ImGui::GetMainViewport()->WorkSize);
}

FVector2 SUI::GetDisplaySize()
{
    return FUIImGui::FromVec2(ImGui::GetIO().DisplaySize);
}

FVector2 SUI::GetPixelScale()
{
    return FUIImGui::FromVec2(ImGui::GetIO().DisplayFramebufferScale);
}

float SUI::GetPixelDensity()
{
    return FMath::Max(ImGui::GetIO().DisplayFramebufferScale.x, 1.0f);
}

float SUI::MeasureTextHeight(FStringView Text, float Width)
{
    const SUIFontScope Scope(EUIFont::Text);
    return ImGui::CalcTextSize(FUIImGui::Begin(Text), FUIImGui::End(Text), false, Width).y;
}

float SUI::GetFieldHeight(EUIFont Font)
{
    return GetLineHeight(Font) + ImGui::GetStyle().FramePadding.y * 2.0f;
}

float SUI::GetButtonWidth(FStringView Label, EUIIcon Icon)
{
    const FString Text = Icon == EUIIcon::None ? FString(Label) : FString::Format("{}  {}", IconText(Icon), Label);
    return MeasureText(Text) + ImGui::GetStyle().FramePadding.x * 2.0f;
}

FVector2 SUI::GetItemSpacing()
{
    return FUIImGui::FromVec2(ImGui::GetStyle().ItemSpacing);
}

bool SUI::BeginWindow(FStringView Title, bool* bOpen)
{
    const float Margin = Scaled(12.0f);
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(Viewport->WorkPos.x + Margin, Viewport->WorkPos.y + Margin), ImGuiCond_FirstUseEver);
    const FString Name(Title);
    const bool bVisible = ImGui::Begin(Name.GetCStr(), bOpen, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PushItemWidth(Scaled(160.0f));
    return bVisible;
}

void SUI::EndWindow()
{
    ImGui::PopItemWidth();
    ImGui::End();
}

void SUI::BeginOverlay(FStringView Id, FVector2 Position, FVector2 Size, EUIOverlay Kind, bool bInteractive)
{
    const FUIColors& Colors = GetStyle().Colors;
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(FUIImGui::ToVec2(Position));
    ImGui::SetNextWindowSize(FUIImGui::ToVec2(Size));
    ImGui::SetNextWindowViewport(Viewport->ID);
    switch (Kind)
    {
    case EUIOverlay::Strip:
        ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(Colors.Chrome.WithAlpha(240)));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        break;
    case EUIOverlay::Corner:
        ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(Colors.Chrome.WithAlpha(217)));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, Scaled(3.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Scaled(9.0f), Scaled(6.0f)));
        break;
    case EUIOverlay::Popup:
        ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(Colors.Raised));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, Scaled(4.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, Scaled(2.0f)));
        break;
    }
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Colors.PopupLine));
    ImGuiWindowFlags Flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;
    if (Size.X <= 0.0f || Size.Y <= 0.0f)
    {
        Flags |= ImGuiWindowFlags_AlwaysAutoResize;
    }
    if (!bInteractive)
    {
        Flags |= ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing;
    }
    const FString Name(Id);
    ImGui::Begin(Name.GetCStr(), nullptr, Flags);
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);

    // The strip's accent edge, under its content
    if (Kind == EUIOverlay::Strip)
    {
        const ImVec2 Min = ImGui::GetWindowPos();
        const ImVec2 Max(Min.x + ImGui::GetWindowWidth(), Min.y + ImGui::GetWindowHeight());
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(Min.x, Max.y - Scaled(2.0f)), Max, FUIImGui::ToU32(Colors.Accent));
    }
    ImGui::PushItemWidth(-FLT_MIN);
}

void SUI::EndOverlay()
{
    ImGui::PopItemWidth();
    ImGui::End();
}

void SUI::BeginFullWindow(FStringView Id, EUISurface Surface)
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(Viewport->WorkPos);
    ImGui::SetNextWindowSize(Viewport->WorkSize);
    ImGui::SetNextWindowViewport(Viewport->ID);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(SUIDraw::SurfaceColor(GetStyle().Colors, Surface)));
    const ImGuiWindowFlags Flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
        | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoNavFocus;
    const FString Name(Id);
    ImGui::Begin(Name.GetCStr(), nullptr, Flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    ImGui::PushItemWidth(-FLT_MIN);
}

void SUI::EndFullWindow()
{
    ImGui::PopItemWidth();
    ImGui::End();
}

void SUI::BeginPanel(FStringView Id, FVector2 Size, EUISurface Surface, bool bBorder)
{
    const FUIColors& Colors = GetStyle().Colors;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, FUIImGui::ToVec4(SUIDraw::SurfaceColor(Colors, Surface)));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Colors.LineSoft));
    const ImGuiChildFlags Flags = ImGuiChildFlags_AlwaysUseWindowPadding | (bBorder ? ImGuiChildFlags_Borders : ImGuiChildFlags_None);
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    ImGui::BeginChild("##Panel", FUIImGui::ToVec2(Size), Flags);
    ImGui::PopStyleColor(2);
    ImGui::PushItemWidth(-FLT_MIN);
}

void SUI::EndPanel()
{
    ImGui::PopItemWidth();
    ImGui::EndChild();
    ImGui::PopID();
}

void SUI::PanelHeader(FStringView Title, FStringView Detail)
{
    const FUIColors& Colors = GetStyle().Colors;
    const ImGuiStyle& Style = ImGui::GetStyle();
    const ImVec2 WindowPosition = ImGui::GetWindowPos();
    const float WindowWidth = ImGui::GetWindowWidth();
    const float Height = Scaled(26.0f);

    // At the top of a panel the strip covers the padding too, edge to edge
    const bool bAtTop = ImGui::GetCursorPosY() <= Style.WindowPadding.y + 0.5f;
    const float Top = bAtTop ? WindowPosition.y : ImGui::GetCursorScreenPos().y;
    const ImVec2 Min(WindowPosition.x, Top);
    const ImVec2 Max(WindowPosition.x + WindowWidth, Top + Height);
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(Colors.PanelHeader), bAtTop ? Style.ChildRounding : 0.0f, ImDrawFlags_RoundCornersTop);
    DrawList->AddLine(ImVec2(Min.x, Max.y - 1.0f), ImVec2(Max.x, Max.y - 1.0f), FUIImGui::ToU32(Colors.LineSoft));

    const SUIFontScope Scope(EUIFont::Strong);
    const float TextTop = Top + (Height - ImGui::GetTextLineHeight()) * 0.5f;
    DrawList->AddText(ImVec2(Min.x + Style.WindowPadding.x + Scaled(2.0f), TextTop), FUIImGui::ToU32(Colors.Text), FUIImGui::Begin(Title), FUIImGui::End(Title));
    if (!Detail.IsEmpty())
    {
        const SUIFontScope DetailScope(EUIFont::Text);
        const float DetailWidth = ImGui::CalcTextSize(FUIImGui::Begin(Detail), FUIImGui::End(Detail)).x;
        DrawList->AddText(ImVec2(Max.x - Style.WindowPadding.x - Scaled(2.0f) - DetailWidth, TextTop), FUIImGui::ToU32(Colors.TextFaint), FUIImGui::Begin(Detail), FUIImGui::End(Detail));
    }

    ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, Max.y + Style.ItemSpacing.y));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
}

// Tables, lists and properties

bool SUI::BeginTable(FStringView Id, TArrayView<const FUIColumn> Columns, float Height, bool bShowHeader)
{
    const ImGuiTableFlags Flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_PadOuterX;
    const FString Name(Id);
    const ImVec2 OuterSize(0.0f, Height > 0.0f ? Height : -FLT_MIN);
    if (!ImGui::BeginTable(Name.GetCStr(), Columns.Num(), Flags, OuterSize))
    {
        return false;
    }
    for (const FUIColumn& Column : Columns)
    {
        const FString Label(Column.Label);
        if (Column.Width > 0.0f)
        {
            ImGui::TableSetupColumn(Label.GetCStr(), ImGuiTableColumnFlags_WidthFixed, Scaled(Column.Width));
        }
        else
        {
            ImGui::TableSetupColumn(Label.GetCStr(), ImGuiTableColumnFlags_WidthStretch, Column.Stretch);
        }
    }
    if (bShowHeader)
    {
        ImGui::TableSetupScrollFreeze(0, 1);
        const SUIFontScope Scope(EUIFont::Small);
        ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(GetStyle().Colors.TextFaint));
        ImGui::TableHeadersRow();
        ImGui::PopStyleColor();
    }
    return true;
}

float SUI::GetTableHeight(int32 Rows, bool bShowHeader)
{
    const ImGuiStyle& ImStyle = ImGui::GetStyle();
    const float Row = FMath::Max(Scaled(GetStyle().Metrics.RowHeight), ImGui::GetFrameHeight() + ImStyle.CellPadding.y * 2.0f);
    const float Header = bShowHeader ? ImGui::GetTextLineHeight() + ImStyle.CellPadding.y * 2.0f : 0.0f;
    return Row * static_cast<float>(FMath::Max(Rows, 1)) + Header + Scaled(4.0f);
}

// The part of a table row left of the table, in the panel's margin: the column of the changed
// mark. It takes the row's color, so the mark sits on the row like the rest of its content
class FUIRowGutter final
{
public: // Functions
    FUIRowGutter() = delete;

    /** The panel that Window's widgets sit in: Window itself, or the nearest window above it that is a top or docked
        window, or a sub-panel with its own padding or border. Plain regions, such as a table's scrolling area, belong
        to the panel around them */
    [[nodiscard]] static ImGuiWindow* FindPanel(ImGuiWindow* Window)
    {
        static constexpr ImGuiChildFlags OwnFrame = ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_Borders | ImGuiChildFlags_FrameStyle;
        while (Window->ParentWindow != nullptr && (Window->Flags & ImGuiWindowFlags_ChildWindow) != 0 && !Window->DockIsActive
            && (Window->Flags & (ImGuiWindowFlags_Popup | ImGuiWindowFlags_ChildMenu)) == 0 && (Window->ChildFlags & OwnFrame) == 0)
        {
            Window = Window->ParentWindow;
        }
        return Window;
    }

    /** The left edge of the rows in the current table: the panel's edge when the table starts in the panel's margin,
        or the table's own edge when other content lies to its left */
    [[nodiscard]] static float GetRowLeft(const ImGuiTable& Table, const ImGuiWindow& Panel)
    {
        const float Edge = Panel.Rect().Min.x;
        return Table.OuterRect.Min.x - Edge <= Panel.WindowPadding.x + SUI::Scaled(2.0f) ? Edge : Table.OuterRect.Min.x;
    }

    /** Fills the current row from the panel's edge to the table with Color, so the row's color reaches the edge; nothing outside a table, or for a transparent color */
    static void Paint(ImU32 Color)
    {
        const ImGuiTable* const Table = ImGui::GetCurrentTable();
        if (Table == nullptr || (Color & IM_COL32_A_MASK) == 0)
        {
            return;
        }
        ImGuiWindow* const Window = ImGui::GetCurrentWindow();
        const float Left = GetRowLeft(*Table, *FindPanel(Window));
        const float Right = Table->OuterRect.Min.x;
        if (Right <= Left)
        {
            return;
        }
        ImDrawList* const DrawList = Window->DrawList;
        DrawList->PushClipRect(ImVec2(Left, Table->BgClipRect.Min.y), ImVec2(Right, Table->BgClipRect.Max.y), false);
        DrawList->AddRectFilled(ImVec2(Left, Table->RowPosY1), ImVec2(Right, Table->RowPosY1 + Table->RowMinHeight), Color);
        DrawList->PopClipRect();
    }
};

void SUI::TableRow(float Height)
{
    // Tall enough for a field and the cell padding above and below it, so a row never grows and its middle is exact
    // The space above and below a field is whole pixels, the same on both sides, so the middle falls on a pixel
    const float Frame = ImGui::GetFrameHeight();
    const float Wanted = FMath::Max(Scaled(Height > 0.0f ? Height : GetStyle().Metrics.RowHeight), Frame + ImGui::GetStyle().CellPadding.y * 2.0f);
    const float Space = FMath::Ceil((Wanted - Frame) * 0.5f);
    ImGui::TableNextRow(ImGuiTableRowFlags_None, Frame + Space * 2.0f);

    // The stripe reaches into the gutter, as the table draws it on the row
    const ImGuiTable* const Table = ImGui::GetCurrentTable();
    if (Table != nullptr && (Table->Flags & ImGuiTableFlags_RowBg) != 0)
    {
        FUIRowGutter::Paint(ImGui::GetColorU32((Table->RowBgColorCounter & 1) != 0 ? ImGuiCol_TableRowBgAlt : ImGuiCol_TableRowBg));
    }
}

void SUI::TableColumn()
{
    // The content sits in the middle of the row: a field or a button fills the frame height there, and text lines up with it
    ImGui::TableNextColumn();
    if (const ImGuiTable* const Table = ImGui::GetCurrentTable())
    {
        const float Top = Table->RowPosY1 + FMath::Max(0.0f, FMath::Round((Table->RowMinHeight - ImGui::GetFrameHeight()) * 0.5f));
        const float Left = ImGui::GetCursorScreenPos().x;
        ImGui::SetCursorScreenPos(ImVec2(Left, Top));

        // An item of no size claims the spot, so a cell may stay empty; the content then starts at the same place
        ImGui::Dummy(ImVec2(0.0f, 0.0f));
        ImGui::SetCursorScreenPos(ImVec2(Left, Top));
    }
    ImGui::AlignTextToFramePadding();
}

void SUI::IndentGuides(int32 Depth, float Step)
{
    // One line per level, in the middle of the level's step, the full height of the row
    const ImGuiTable* const Table = ImGui::GetCurrentTable();
    if (Table == nullptr || Depth <= 0)
    {
        return;
    }
    const float Left = ImGui::GetCursorScreenPos().x;
    const ImU32 Color = FUIImGui::ToU32(GetStyle().Colors.Line);
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    for (int32 Level = 0; Level < Depth; ++Level)
    {
        const float X = FMath::Round(Left + Scaled(Step) * (static_cast<float>(Level) + 0.5f));
        DrawList->AddLine(ImVec2(X + 0.5f, Table->RowPosY1), ImVec2(X + 0.5f, Table->RowPosY1 + Table->RowMinHeight), Color, 1.0f);
    }
}

bool SUI::Splitter(FStringView Id, float& Size, float Min, float Max, float Height, bool bShrinksRight)
{
    // A grip as wide as the gap between the areas; the line in it shows on hover and while dragged
    const float Width = ImGui::GetStyle().ItemSpacing.x;
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    ImGui::InvisibleButton("##Splitter", ImVec2(Width, Height));
    ImGui::PopID();
    const bool bActive = ImGui::IsItemActive();
    const bool bHovered = ImGui::IsItemHovered();
    if (bActive || bHovered)
    {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    }
    if (bActive)
    {
        const float Moved = ImGui::GetIO().MouseDelta.x;
        Size = FMath::Clamp(Size + (bShrinksRight ? -Moved : Moved), Min, FMath::Max(Min, Max));
    }
    if (bActive || bHovered)
    {
        const ImVec2 TopLeft = ImGui::GetItemRectMin();
        const float X = FMath::Round(TopLeft.x + Width * 0.5f);
        const FUIColors& Colors = GetStyle().Colors;
        ImGui::GetWindowDrawList()->AddLine(ImVec2(X, TopLeft.y), ImVec2(X, TopLeft.y + Height), FUIImGui::ToU32(bActive ? Colors.Accent : Colors.Line), Scaled(2.0f));
    }
    return ImGui::IsItemDeactivated();
}

bool SUI::SelectableRow(FStringView Id, bool bSelected, float Height)
{
    // The highlight covers the whole row, from its top padding, while the content after it stays in the middle
    const ImVec2 Start = ImGui::GetCursorPos();
    float RowHeight = Scaled(Height > 0.0f ? Height : GetStyle().Metrics.RowHeight) - ImGui::GetStyle().CellPadding.y * 2.0f;
    if (const ImGuiTable* const Table = ImGui::GetCurrentTable(); Table != nullptr && Height <= 0.0f)
    {
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, Table->RowPosY1 + Table->RowCellPaddingY));
        RowHeight = Table->RowMinHeight - Table->RowCellPaddingY * 2.0f;

        // A selectable sits lower by the line's text offset; the row's own top is where it belongs, or the row grows
        ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset = 0.0f;
    }
    const FString Label = FString::Format("##{}", Id);
    const ImGuiSelectableFlags Flags = ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap | ImGuiSelectableFlags_AllowDoubleClick;

    // In a table, the selectable only takes the clicks: the row's background shows its state, over the whole row and its gutter
    const bool bInTable = ImGui::GetCurrentTable() != nullptr;
    if (bInTable)
    {
        ImGui::PushStyleColor(ImGuiCol_Header, IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, IM_COL32(0, 0, 0, 0));
    }
    const bool bClicked = ImGui::Selectable(Label.GetCStr(), bSelected, Flags, ImVec2(0.0f, RowHeight));
    if (bInTable)
    {
        ImGui::PopStyleColor(3);
        const ImGuiCol State = ImGui::IsItemActive() ? ImGuiCol_HeaderActive : (ImGui::IsItemHovered() ? ImGuiCol_HeaderHovered : (bSelected ? ImGuiCol_Header : ImGuiCol_COUNT));
        if (State != ImGuiCol_COUNT)
        {
            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, ImGui::GetColorU32(State));
            FUIRowGutter::Paint(ImGui::GetColorU32(State));
        }
    }
    ImGui::SetCursorPos(Start);
    ImGui::AlignTextToFramePadding();
    return bClicked;
}

void SUI::EndTable()
{
    ImGui::EndTable();
}

bool SUI::WasDoubleClicked()
{
    return ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
}

float SUI::GetPanelMargin()
{
    return Scaled(GetStyle().Metrics.WindowPadding.X);
}

bool SUI::IsCtrlDown()
{
    return ImGui::GetIO().KeyCtrl;
}

bool SUI::IsShiftDown()
{
    return ImGui::GetIO().KeyShift;
}

bool SUI::IsAltDown()
{
    return ImGui::GetIO().KeyAlt;
}

bool SUI::IsKeyDown(FStringView Key)
{
    const ImGuiKey Found = SUIDraw::FindKey(Key);
    return Found != ImGuiKey_None && ImGui::IsKeyDown(Found);
}

bool SUI::IsAnyItemActive()
{
    return ImGui::IsAnyItemActive();
}

bool SUI::WantsKeyboard()
{
    return ImGui::GetIO().WantCaptureKeyboard;
}

bool SUI::WantsMouse()
{
    return ImGui::GetIO().WantCaptureMouse;
}

void SUI::FocusNext()
{
    ImGui::SetKeyboardFocusHere();
}

void SUI::KeepLastVisible()
{
    ImGui::ScrollToItem(ImGuiScrollFlags_KeepVisibleEdgeY);
}

bool SUI::IsShortcutPressed(FStringView Shortcut, bool bWhileTyping)
{
    if (ImGui::GetIO().WantTextInput && !bWhileTyping)
    {
        return false;
    }

    // The modifiers must match exactly, so Ctrl Z is not Ctrl Shift Z
    bool bCtrl = false;
    bool bShift = false;
    bool bAlt = false;
    ImGuiKey Key = ImGuiKey_None;
    for (const FString& Word : FString(Shortcut).Split(" ", true))
    {
        if (Word == "Ctrl")
        {
            bCtrl = true;
        }
        else if (Word == "Shift")
        {
            bShift = true;
        }
        else if (Word == "Alt")
        {
            bAlt = true;
        }
        else
        {
            Key = SUIDraw::FindKey(Word);
        }
    }
    const ImGuiIO& IO = ImGui::GetIO();
    return Key != ImGuiKey_None && IO.KeyCtrl == bCtrl && IO.KeyShift == bShift && IO.KeyAlt == bAlt && ImGui::IsKeyPressed(Key, false);
}

bool SUI::BeginProperties(FStringView Id)
{
    const FString Name(Id);
    const ImGuiTableFlags Flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_PadOuterX;
    if (!ImGui::BeginTable(Name.GetCStr(), 2, Flags))
    {
        return false;
    }
    ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthStretch, 0.42f);
    ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.58f);
    return true;
}

void SUI::Property(FStringView Label)
{
    TableRow();
    TableColumn();
    Text(Label, EUITone::Muted);
    TableColumn();
    ImGui::SetNextItemWidth(-FLT_MIN);
}

void SUI::MarkRowChanged()
{
    // Over the row's left edge, always the same distance from it, whether the row is in the panel itself, in a
    // table, or in a list inside the panel: every mark lines up, and none takes space of its own
    ImGuiWindow* const Panel = FUIRowGutter::FindPanel(ImGui::GetCurrentWindow());
    const ImGuiTable* const RowTable = ImGui::GetCurrentTable();
    const float Edge = RowTable != nullptr ? FUIRowGutter::GetRowLeft(*RowTable, *Panel) : Panel->Rect().Min.x;
    const float Center = Edge + Scaled(5.0f);
    // In a table, the middle of the row; elsewhere, the middle of the frame-high line that starts here
    const float Middle = RowTable != nullptr ? RowTable->RowPosY1 + RowTable->RowMinHeight * 0.5f : ImGui::GetCursorScreenPos().y + ImGui::GetFrameHeight() * 0.5f;
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->PushClipRect(Panel->Rect().Min, Panel->Rect().Max, false);
    DrawList->AddCircleFilled(ImVec2(Center, Middle), Scaled(2.5f), FUIImGui::ToU32(GetStyle().Colors.Accent));
    DrawList->PopClipRect();
}

void SUI::Property(FStringView Label, bool bChanged)
{
    TableRow();
    TableColumn();
    if (bChanged)
    {
        MarkRowChanged();
    }
    Text(Label, bChanged ? EUITone::Normal : EUITone::Muted);
    TableColumn();
    ImGui::SetNextItemWidth(-FLT_MIN);
}

void SUI::ClosePopup()
{
    ImGui::CloseCurrentPopup();
}

void SUI::CopyToClipboard(FStringView Text)
{
    ImGui::SetClipboardText(FString(Text).GetCStr());
}

FString SUI::GetClipboard()
{
    const char* const Text = ImGui::GetClipboardText();
    return Text != nullptr ? FString(Text) : FString();
}

FString SUI::TakePressedShortcut()
{
    // The names that shortcuts use, as the key parser reads them
    TArray<FString> Names;
    for (char Letter = 'A'; Letter <= 'Z'; ++Letter)
    {
        Names.Add(FString(FStringView(&Letter, 1)));
    }
    for (char Digit = '0'; Digit <= '9'; ++Digit)
    {
        Names.Add(FString(FStringView(&Digit, 1)));
    }
    for (int32 Number = 1; Number <= 12; ++Number)
    {
        Names.Add(FString::Format("F{}", Number));
    }
    for (const FStringView Named : {"Del", "Esc", "Enter", "Space", "Tab", "Backspace", "Insert", "Home", "End", "PageUp", "PageDown", "Up", "Down", "Left", "Right"})
    {
        Names.Add(FString(Named));
    }
    const ImGuiIO& Input = ImGui::GetIO();
    for (const FString& Name : Names)
    {
        const ImGuiKey Key = SUIDraw::FindKey(Name);
        if (Key != ImGuiKey_None && ImGui::IsKeyPressed(Key, false))
        {
            return FString::Format("{}{}{}{}", Input.KeyCtrl ? "Ctrl " : "", Input.KeyShift ? "Shift " : "", Input.KeyAlt ? "Alt " : "", Name);
        }
    }
    return FString();
}

bool SUI::WasBackgroundRightClicked()
{
    const float Limit = ImGui::GetIO().MouseDragThreshold;
    return ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && !ImGui::IsAnyItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right) && ImGui::GetIO().MouseDragMaxDistanceSqr[ImGuiMouseButton_Right] < Limit * Limit;
}

bool SUI::WasRightClicked()
{
    // A drag of a few pixels still counts as a click; a longer one pans or orbits instead
    const float Limit = ImGui::GetIO().MouseDragThreshold;
    return ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && ImGui::IsMouseReleased(ImGuiMouseButton_Right) && ImGui::GetIO().MouseDragMaxDistanceSqr[ImGuiMouseButton_Right] < Limit * Limit;
}

void SUI::EndProperties()
{
    ImGui::EndTable();
}

void SUI::BeginLog(FStringView Id, FVector2 Size, EUILog Kind)
{
    const FUIColors& Colors = GetStyle().Colors;
    const bool bBoxed = Kind == EUILog::Boxed;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, FUIImGui::ToVec4(bBoxed ? Colors.Field : FColor::Transparent()));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Colors.LineSoft));
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    ImGui::BeginChild("##Log", FUIImGui::ToVec2(Size), bBoxed ? ImGuiChildFlags_Borders : ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar);
    ImGui::PopStyleColor(2);

    // The lines read how to draw from the log's window
    ImGui::GetStateStorage()->SetInt(ImGui::GetID("##LogKind"), static_cast<int32>(Kind));
    PushFont(EUIFont::Mono);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
}

void SUI::LogLine(FStringView Text, EUITone Tone)
{
    LogEntry("", "", Text, Tone);
}

void SUI::LogEntry(FStringView Time, FStringView Category, FStringView Message, EUITone Tone)
{
    const FUIColors& Colors = GetStyle().Colors;
    const EUILog Kind = static_cast<EUILog>(ImGui::GetStateStorage()->GetInt(ImGui::GetID("##LogKind"), 0));
    const float LineHeight = Kind == EUILog::Rows ? Scaled(20.0f) : FMath::Round(ImGui::GetTextLineHeight() * 1.55f);
    const ImVec2 Min = ImGui::GetCursorScreenPos();
    const ImVec2 Max(Min.x + FMath::Max(ImGui::GetContentRegionAvail().x, ImGui::GetWindowWidth()), Min.y + LineHeight);
    const int32 Index = static_cast<int32>(ImGui::GetCursorPosY() / LineHeight);
    if (Kind == EUILog::Rows)
    {
        ImGui::GetWindowDrawList()->AddRectFilled(Min, Max, FUIImGui::ToU32(Index % 2 == 0 ? Colors.Panel : Colors.RowAlt));
    }
    else if (Kind == EUILog::Boxed && Index % 2 == 1)
    {
        ImGui::GetWindowDrawList()->AddRectFilled(Min, Max, FUIImGui::ToU32(Colors.Panel));
    }

    const FColor NormalColor = Kind == EUILog::Plain ? Colors.Text : Colors.TextCode;
    const FColor Color = Tone == EUITone::Normal ? NormalColor : FUIStyles::GetToneColor(GetStyle(), Tone);
    const float Padding = Scaled(Kind == EUILog::Boxed ? 6.0f : 10.0f);
    const float Top = Min.y + (LineHeight - ImGui::GetTextLineHeight()) * 0.5f;
    float X = Min.x + Padding;
    if (!Time.IsEmpty())
    {
        ImGui::SetCursorScreenPos(ImVec2(X, Top));
        SUIDraw::ColoredText(Time, Colors.TextQuiet);
        X += ImGui::CalcTextSize(FUIImGui::Begin(Time), FUIImGui::End(Time)).x + Scaled(10.0f);
    }
    if (!Category.IsEmpty())
    {
        ImGui::SetCursorScreenPos(ImVec2(X, Top));
        SUIDraw::ColoredText(Category, Tone == EUITone::Normal ? Colors.TextFaint : Color);
        X += FMath::Max(Scaled(88.0f), ImGui::CalcTextSize(FUIImGui::Begin(Category), FUIImGui::End(Category)).x) + Scaled(10.0f);
    }
    ImGui::SetCursorScreenPos(ImVec2(X, Top));
    SUIDraw::ColoredText(Message, Color);
    ImGui::SetCursorScreenPos(ImVec2(Min.x, Max.y));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
}

void SUI::EndLog(bool bFollow)
{
    ImGui::PopStyleVar();
    PopFont();
    if (bFollow && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f)
    {
        ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();
    ImGui::PopID();
}

bool SUI::BeginTabs(FStringView Id)
{
    const FString Name(Id);
    return ImGui::BeginTabBar(Name.GetCStr());
}

bool SUI::BeginTab(FStringView Label)
{
    const FString Name(Label);
    return ImGui::BeginTabItem(Name.GetCStr());
}

void SUI::EndTab()
{
    ImGui::EndTabItem();
}

void SUI::EndTabs()
{
    ImGui::EndTabBar();
}

// Menus

bool SUI::BeginMainMenuBar()
{
    // A 30 px bar: the frame padding sets its height, and the menus in it keep the usual padding
    const float BarHeight = Scaled(30.0f);
    const float Padding = FMath::Max((BarHeight - ImGui::GetFontSize()) * 0.5f, ImGui::GetStyle().FramePadding.y);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, Padding));
    const bool bOpen = ImGui::BeginMainMenuBar();
    ImGui::PopStyleVar();
    return bOpen;
}

void SUI::EndMainMenuBar()
{
    ImGui::EndMainMenuBar();
}

bool SUI::BeginBottomBar(FStringView Id, float Height, EUISurface Surface)
{
    // A side bar of the main viewport: ImGui takes its height out of the work area that the dock space fills
    const FUIColors& Colors = GetStyle().Colors;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(SUIDraw::SurfaceColor(Colors, Surface)));
    ImGui::PushStyleColor(ImGuiCol_MenuBarBg, FUIImGui::ToVec4(SUIDraw::SurfaceColor(Colors, Surface)));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Colors.Line));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Scaled(8.0f), Scaled(3.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    const FString Name = FString::Format("##{}", Id);
    const ImGuiWindowFlags Flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse;
    const bool bOpen = ImGui::BeginViewportSideBar(Name.GetCStr(), ImGui::GetMainViewport(), ImGuiDir_Down, Scaled(Height), Flags);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(3);
    return bOpen;
}

void SUI::EndBottomBar()
{
    ImGui::End();
}

void SUI::MenuBarBrand(FStringView Name)
{
    TextInFont(Name, EUIFont::Strong);
    SameLine(Scaled(10.0f));
}

bool SUI::BeginMenu(FStringView Label, bool bEnabled)
{
    // The menu's window takes the border while it begins
    // Inside a menu, the label lines up with the items' titles, after their mark column
    const FString Text(Label);
    const bool bInMenu = ImGui::GetCurrentWindow()->DC.LayoutType == ImGuiLayoutType_Vertical;
    const float Indent = Scaled(12.0f) + Scaled(8.0f);
    if (bInMenu)
    {
        ImGui::Indent(Indent);
    }
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(GetStyle().Colors.PopupLine));
    const bool bOpen = ImGui::BeginMenu(Text.GetCStr(), bEnabled);
    ImGui::PopStyleColor();
    if (bInMenu)
    {
        // The indent belongs to the outer menu; the submenu's own window starts without it
        ImGuiWindow* const Outer = bOpen ? ImGui::GetCurrentWindow()->ParentWindow : ImGui::GetCurrentWindow();
        if (Outer != nullptr)
        {
            Outer->DC.Indent.x -= Indent;
            Outer->DC.CursorPos.x = Outer->Pos.x + Outer->DC.Indent.x + Outer->DC.ColumnsOffset.x;
        }
    }
    return bOpen;
}

void SUI::EndMenu()
{
    ImGui::EndMenu();
}

void SUI::OpenPopupMenu(FStringView Id)
{
    const FString Name(Id);
    ImGui::OpenPopup(Name.GetCStr());
}

bool SUI::BeginPopupMenu(FStringView Id)
{
    const FString Name(Id);
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(GetStyle().Colors.PopupLine));
    const bool bOpen = ImGui::BeginPopup(Name.GetCStr());
    ImGui::PopStyleColor();
    return bOpen;
}

void SUI::EndPopupMenu()
{
    ImGui::EndPopup();
}

bool SUI::MenuItem(FStringView Label, FStringView Shortcut, bool bChecked, bool bEnabled)
{
    return SUIDraw::MenuRow(Label, bChecked ? SUIDraw::EMenuMark::Check : SUIDraw::EMenuMark::None, Label, Shortcut, bEnabled);
}

bool SUI::ToneMenuItem(FStringView Label, FStringView Shortcut, EUITone Tone, bool bEnabled)
{
    return SUIDraw::MenuRow(Label, SUIDraw::EMenuMark::None, Label, Shortcut, bEnabled, Tone);
}

void SUI::PanelMenuItems()
{
    MUIContext& Context = MUIContext::Get();
    MUIPanelRegistry& Panels = Context.GetPanels();

    // Groups in the order their first panel registered
    TArray<FString> Groups;
    for (const FUIPanel& Panel : Panels.GetPanels())
    {
        Groups.AddUnique(Panel.Desc.Group);
    }
    if (Groups.IsEmpty())
    {
        Text("No panels.", EUITone::Faint);
        return;
    }

    for (const FString& Group : Groups)
    {
        SUIDraw::MenuSection(Group);
        for (const FUIPanel& Panel : Panels.GetPanels())
        {
            if (Panel.Desc.Group != Group)
            {
                continue;
            }
            const SUIDraw::EMenuMark Mark = Panel.bOpen ? SUIDraw::EMenuMark::Check : SUIDraw::EMenuMark::None;
            if (SUIDraw::MenuRow(Panel.Desc.Id, Mark, Panel.Desc.Title, "", true))
            {
                if (Panel.bOpen && Context.IsPanelInFront(Panel.Desc.Id) && Panel.Desc.bCanClose)
                {
                    Panels.SetOpen(Panel.Desc.Id, false);
                }
                else
                {
                    Context.FocusPanel(Panel.Desc.Id);
                }
            }
        }
    }
}

void SUI::LayoutMenuItems()
{
    MUIContext& Context = MUIContext::Get();
    Separator();
    SUIDraw::MenuSection("Layouts");
    for (const FString& Name : Context.GetLayoutNames())
    {
        const SUIDraw::EMenuMark Mark = Name == Context.GetLayoutName() ? SUIDraw::EMenuMark::Dot : SUIDraw::EMenuMark::None;
        if (SUIDraw::MenuRow(FString::Format("Layout.{}", Name), Mark, Name, MUIContext::IsPresetLayout(Name) ? "engine" : "yours", true))
        {
            Context.ApplyLayout(Name);
        }
    }
    if (MenuItem("Save Layout as\xE2\x80\xA6"))
    {
        Context.OpenSaveLayoutDialog();
    }
    if (MenuItem(FString::Format("Reset to {}", Context.GetDefaultLayout())))
    {
        Context.ResetLayout();
        Context.Notify(EUINotify::Info, FString::Format("Layout reset to {}.", Context.GetDefaultLayout()));
    }
}

float SUI::GetLayoutStatusWidth()
{
    const MUIContext& Context = MUIContext::Get();
    float Width = MeasureText("Layout:", EUIFont::Small) + Scaled(4.0f) + MeasureText(Context.GetLayoutName(), EUIFont::Small) + ImGui::GetStyle().ItemSpacing.x;
    if (Context.IsLayoutModified())
    {
        Width += Scaled(4.0f) + MeasureText("\xC2\xB7 modified", EUIFont::Small);
    }
    return Width;
}

void SUI::LayoutStatus()
{
    const MUIContext& Context = MUIContext::Get();
    const FString Name = Context.GetLayoutName();
    const FStringView Modified = "\xC2\xB7 modified";
    const float Width = GetLayoutStatusWidth();
    const float Right = ImGui::GetWindowContentRegionMax().x;
    if (ImGui::GetCursorPosX() < Right - Width)
    {
        ImGui::SetCursorPosX(Right - Width);
    }
    const SUIFontScope Scope(EUIFont::Small);
    Text("Layout:", EUITone::Faint);
    SameLine(Scaled(4.0f));
    Text(Name);
    if (Context.IsLayoutModified())
    {
        SameLine(Scaled(4.0f));
        Text(Modified, EUITone::Faint);
    }
}

// Feedback

void SUI::Tooltip(FStringView Text)
{
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
    {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(Scaled(320.0f));
        ImGui::TextUnformatted(FUIImGui::Begin(Text), FUIImGui::End(Text));
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

bool SUI::BeginTooltipPanel()
{
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
    {
        return false;
    }
    ImGui::BeginTooltip();
    return true;
}

void SUI::EndTooltipPanel()
{
    ImGui::EndTooltip();
}

bool SUI::BeginDragSource(FStringView Type, FStringView Payload)
{
    if (!ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
    {
        return false;
    }
    const FString TypeText(Type);
    ImGui::SetDragDropPayload(TypeText.GetCStr(), Payload.GetData(), Payload.Len(), ImGuiCond_Once);
    return true;
}

void SUI::EndDragSource()
{
    ImGui::EndDragDropSource();
}

TOptional<FString> SUI::GetDragged(FStringView Type)
{
    const ImGuiPayload* const Payload = ImGui::GetDragDropPayload();
    const FString TypeText(Type);
    if (Payload == nullptr || !Payload->IsDataType(TypeText.GetCStr()))
    {
        return {};
    }
    return FString(FStringView(static_cast<const char*>(Payload->Data), static_cast<int32>(Payload->DataSize)));
}

void SUI::ProgressBar(float Fraction, FStringView Overlay)
{
    const FString Text(Overlay);
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, FUIImGui::ToVec4(GetStyle().Colors.Accent));
    ImGui::ProgressBar(FMath::Clamp(Fraction, 0.0f, 1.0f), ImVec2(-FLT_MIN, 0.0f), Overlay.IsEmpty() ? nullptr : Text.GetCStr());
    ImGui::PopStyleColor();
}

void SUI::CommandLine(FStringView Command)
{
    TextInFont("Same as running", EUIFont::Small, EUITone::Faint);

    TStaticArray<char, MaxTextFieldLength + 1> Buffer;
    const int32 Length = FMath::Min(Command.Len(), MaxTextFieldLength);
    std::memcpy(Buffer.GetData(), Command.GetData(), static_cast<size_t>(Length));
    Buffer[Length] = '\0';

    ImGui::PushID(FUIImGui::Begin(Command), FUIImGui::End(Command));
    const float CopyWidth = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x;
    {
        const SUIFontScope Scope(EUIFont::Mono);
        ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(GetStyle().Colors.TextCode));
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - CopyWidth);
        ImGui::InputText("##Command", Buffer.GetData(), static_cast<size_t>(Buffer.Num()), ImGuiInputTextFlags_ReadOnly);
        ImGui::PopStyleColor();
    }
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
    if (IconButton(EUIIcon::Copy, "Copy the command"))
    {
        ImGui::SetClipboardText(Buffer.GetData());
        Notify(EUINotify::Success, "Copied the command.");
    }
    ImGui::PopID();
}

void SUI::Notify(EUINotify Kind, FStringView Text)
{
    MUIContext::Get().Notify(Kind, Text);
}

void SUI::OpenConfirm(FStringView Id)
{
    const FString Name(Id);
    ImGui::OpenPopup(Name.GetCStr());
}

EUIConfirm SUI::ConfirmDialog(FStringView Id, FStringView Title, FStringView Text, FStringView ConfirmLabel, EUIButton ConfirmKind)
{
    EUIConfirm Result = EUIConfirm::Waiting;
    if (BeginDialog(Id))
    {
        SUI::Title(Title);
        Space(4.0f);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + Scaled(DialogWidth));
        SUIDraw::ColoredText(Text, GetStyle().Colors.TextMuted);
        ImGui::PopTextWrapPos();
        Result = DialogButtons(ConfirmLabel, ConfirmKind);
        EndDialog();
    }
    return Result;
}

bool SUI::BeginDialog(FStringView Id)
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(Viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Scaled(16.0f), Scaled(14.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, Scaled(6.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(GetStyle().Colors.PopupLine));
    const FString Name(Id);
    const ImGuiWindowFlags Flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;
    const bool bOpen = ImGui::BeginPopupModal(Name.GetCStr(), nullptr, Flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    return bOpen;
}

void SUI::EndDialog()
{
    ImGui::EndPopup();
}

void SUI::CloseDialog()
{
    ImGui::CloseCurrentPopup();
}

EUIConfirm SUI::DialogButtons(FStringView ConfirmLabel, EUIButton ConfirmKind, bool bCanConfirm)
{
    // Enter takes the default: the confirm button, or Cancel when the confirm button destroys something
    const bool bEnter = ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
    const bool bConfirmIsDefault = ConfirmKind != EUIButton::Danger;
    Space(12.0f);
    const float Left = ImGui::GetCursorPosX();
    {
        const SUIFontScope Scope(EUIFont::Small);
        ImGui::AlignTextToFramePadding();
        SUIDraw::ColoredText("Enter = default \xC2\xB7 Esc = cancel", GetStyle().Colors.TextFaint);
    }
    const float ButtonsWidth = GetButtonWidth("Cancel") + GetButtonWidth(ConfirmLabel) + ImGui::GetStyle().ItemSpacing.x;
    ImGui::SameLine(FMath::Max(Left + Scaled(DialogWidth) - ButtonsWidth, ImGui::GetCursorPosX()));

    // The confirm button first, then Cancel at the end of the row
    EUIConfirm Result = EUIConfirm::Waiting;
    {
        const SUIDisabledScope Disabled(!bCanConfirm);
        if (Button(ConfirmLabel, ConfirmKind) || (bEnter && bConfirmIsDefault && bCanConfirm))
        {
            Result = EUIConfirm::Confirmed;
        }
    }
    SameLine();
    if (Button("Cancel", EUIButton::Ghost) || ImGui::IsKeyPressed(ImGuiKey_Escape) || (bEnter && !bConfirmIsDefault))
    {
        Result = EUIConfirm::Cancelled;
    }
    if (Result != EUIConfirm::Waiting)
    {
        ImGui::CloseCurrentPopup();
    }
    return Result;
}

FString SUI::IconText(EUIIcon Icon)
{
    if (Icon == EUIIcon::None)
    {
        return FString();
    }

    // Every icon is in the Basic Multilingual Plane, so its UTF-8 form has three bytes
    const uint32 Code = static_cast<uint32>(Icon);
    const char Bytes[3] = {
        static_cast<char>(0xE0 | (Code >> 12)),
        static_cast<char>(0x80 | ((Code >> 6) & 0x3F)),
        static_cast<char>(0x80 | (Code & 0x3F)),
    };
    return FString(FStringView(Bytes, 3));
}

const FUIStyle& SUI::GetStyle()
{
    return MUIContext::Get().GetStyle();
}

void SUI::BeginDisabled(bool bDisabled)
{
    ImGui::BeginDisabled(bDisabled);
}

void SUI::EndDisabled()
{
    ImGui::EndDisabled();
}

void SUI::PushFont(EUIFont Font)
{
    const MUIContext& Context = MUIContext::Get();
    ImGui::PushFont(Context.GetFont(Font), Context.GetFontSize(Font));
}

void SUI::PopFont()
{
    ImGui::PopFont();
}

SUIFontScope::SUIFontScope(EUIFont Font)
{
    SUI::PushFont(Font);
}

SUIFontScope::~SUIFontScope()
{
    SUI::PopFont();
}

SUIIdScope::SUIIdScope(FStringView Id)
{
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
}

SUIIdScope::~SUIIdScope()
{
    ImGui::PopID();
}

SUIDisabledScope::SUIDisabledScope(bool bDisabled)
{
    SUI::BeginDisabled(bDisabled);
}

SUIDisabledScope::~SUIDisabledScope()
{
    SUI::EndDisabled();
}
