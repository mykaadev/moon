#include "UI/Libraries/LUIDrawLibrary.h"

#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"

#include <imgui_internal.h>

void LUIDrawLibrary::Chip(FStringView Text, const FUIChipColors& Colors, float Rounding)
{
    // The text of the widgets beside the chip: in a line of its own, a chip leaves room for one with a frame
    const ImGuiWindowTempData& Line = ImGui::GetCurrentWindow()->DC;
    const bool bFirst = Line.CurrLineSize.y <= 0.0f && Line.CurrLineTextBaseOffset <= 0.0f;
    const float TextTop = bFirst ? ImGui::GetStyle().FramePadding.y : Line.CurrLineTextBaseOffset;
    const float Middle = TextTop + ImGui::GetTextLineHeight() * 0.5f;

    // The chip has a smaller font, so its middle goes on the middle of that text
    const MUIFontScope Scope(EUIFont::Section);
    const ImVec2 TextSize = ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text));
    const ImVec2 Padding(LUILibrary::Scaled(7.0f), LUILibrary::Scaled(2.0f));
    const ImVec2 Size(TextSize.x + Padding.x * 2.0f, TextSize.y + Padding.y * 2.0f);

    const ImVec2 Start = ImGui::GetCursorScreenPos();
    const ImVec2 Min(Start.x, LMathLibrary::Round(Start.y + Middle - Size.y * 0.5f));
    const ImVec2 Max(Min.x + Size.x, Min.y + Size.y);
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->AddRectFilled(Min, Max, LUIImGuiLibrary::ToU32(Colors.Background), Rounding <= 0.5f ? Size.y * Rounding : Rounding);
    DrawList->AddText(ImVec2(Min.x + Padding.x, Min.y + Padding.y), LUIImGuiLibrary::ToU32(Colors.Text), LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text));

    // Text that follows in the line sits beside the text of the chip
    const ImVec2 Room(Size.x, LMathLibrary::Max(Size.y, ImGui::GetFrameHeight()));
    ImGui::ItemSize(Room, TextTop);
    ImGui::ItemAdd(ImRect(Start, ImVec2(Start.x + Room.x, Start.y + Room.y)), 0);
}

float LUIDrawLibrary::GetMenuRowHeight()
{
    return LUILibrary::Scaled(LUILibrary::GetStyle().Metrics.RowHeight + 2.0f) - ImGui::GetStyle().ItemSpacing.y;
}

bool LUIDrawLibrary::MenuRow(FStringView Id, EUIMenuMark Mark, FStringView Title, FStringView Note, bool bEnabled, EUITone Tone, FStringView Badge)
{
    const FUIStyle& Style = LUILibrary::GetStyle();
    const float Height = GetMenuRowHeight();
    const float MarkWidth = LUILibrary::Scaled(12.0f);
    const float Gap = LUILibrary::Scaled(8.0f);
    const float TitleWidth = ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Title), LUIImGuiLibrary::End(Title)).x;
    float NoteWidth = 0.0f;
    if (!Note.IsEmpty())
    {
        const MUIFontScope Scope(EUIFont::Small);
        NoteWidth = ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Note), LUIImGuiLibrary::End(Note)).x;
    }
    const float BadgePadding = LUILibrary::Scaled(5.0f);
    ImVec2 BadgeText(0.0f, 0.0f);
    if (!Badge.IsEmpty())
    {
        const MUIFontScope Scope(EUIFont::Section);
        BadgeText = ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Badge), LUIImGuiLibrary::End(Badge));
    }
    const float BadgeWidth = Badge.IsEmpty() ? 0.0f : Gap + BadgeText.x + BadgePadding * 2.0f;

    // The row is as wide as its parts, so the menu grows to fit, and its highlight fills the menu
    const ImVec2 Start = ImGui::GetCursorScreenPos();
    const float Right = Start.x + LMathLibrary::Max(ImGui::GetContentRegionAvail().x, MarkWidth + Gap + TitleWidth + BadgeWidth);
    const float Width = MarkWidth + Gap + TitleWidth + BadgeWidth + (Note.IsEmpty() ? 0.0f : Gap * 3.0f + NoteWidth);
    ImGui::PushID(LUIImGuiLibrary::Begin(Id), LUIImGuiLibrary::End(Id));
    const ImGuiSelectableFlags Flags = static_cast<ImGuiSelectableFlags>(ImGuiSelectableFlags_SpanAvailWidth) | (bEnabled ? ImGuiSelectableFlags_None : ImGuiSelectableFlags_Disabled);
    const bool bChosen = ImGui::Selectable("##Row", false, Flags, ImVec2(Width, Height));
    ImGui::PopID();

    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    const float Middle = Start.y + Height * 0.5f;
    const ImU32 AccentColor = LUIImGuiLibrary::ToU32(bEnabled ? Style.Colors.Accent : Style.Colors.TextQuiet);
    if (Mark == EUIMenuMark::Check)
    {
        const FString Glyph = LUILibrary::IconText(EUIIcon::Check);
        const ImVec2 GlyphSize = ImGui::CalcTextSize(Glyph.GetCStr());
        DrawList->AddText(ImVec2(Start.x + (MarkWidth - GlyphSize.x) * 0.5f, Middle - GlyphSize.y * 0.5f), AccentColor, Glyph.GetCStr());
    }
    else if (Mark == EUIMenuMark::Dot)
    {
        DrawList->AddCircleFilled(ImVec2(Start.x + MarkWidth * 0.5f, Middle), LUILibrary::Scaled(3.0f), AccentColor);
    }
    const float TextTop = Middle - ImGui::GetTextLineHeight() * 0.5f;
    DrawList->AddText(ImVec2(Start.x + MarkWidth + Gap, TextTop), LUIImGuiLibrary::ToU32(bEnabled ? LUIStylesLibrary::GetToneColor(Style, Tone) : Style.Colors.TextQuiet), LUIImGuiLibrary::Begin(Title), LUIImGuiLibrary::End(Title));
    if (!Badge.IsEmpty())
    {
        // A small purple tag after the title, such as the mark of an item that a module added
        const MUIFontScope Scope(EUIFont::Section);
        const ImVec2 Min(Start.x + MarkWidth + Gap + TitleWidth + Gap, Middle - BadgeText.y * 0.5f - LUILibrary::Scaled(1.0f));
        const ImVec2 Max(Min.x + BadgeText.x + BadgePadding * 2.0f, Middle + BadgeText.y * 0.5f + LUILibrary::Scaled(1.0f));
        const FUIChipColors Chip = LUIStylesLibrary::GetChipColors(Style, EUITone::Special);
        DrawList->AddRectFilled(Min, Max, LUIImGuiLibrary::ToU32(Chip.Background), LUILibrary::Scaled(3.0f));
        DrawList->AddText(ImVec2(Min.x + BadgePadding, Min.y + LUILibrary::Scaled(1.0f)), LUIImGuiLibrary::ToU32(bEnabled ? Chip.Text : Style.Colors.TextQuiet),
            LUIImGuiLibrary::Begin(Badge), LUIImGuiLibrary::End(Badge));
    }
    if (!Note.IsEmpty())
    {
        const MUIFontScope Scope(EUIFont::Small);
        DrawList->AddText(ImVec2(Right - NoteWidth, Middle - ImGui::GetTextLineHeight() * 0.5f), LUIImGuiLibrary::ToU32(Style.Colors.TextFaint), LUIImGuiLibrary::Begin(Note), LUIImGuiLibrary::End(Note));
    }
    return bChosen;
}

void LUIDrawLibrary::MenuSection(FStringView Text)
{
    ImGui::Dummy(ImVec2(0.0f, LUILibrary::Scaled(2.0f)));

    LUILibrary::SectionLabel(Text);
}

void LUIDrawLibrary::ColoredText(FStringView Text, FColor Color)
{
    ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(Color));
    ImGui::TextUnformatted(LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text));
    ImGui::PopStyleColor();
}

bool LUIDrawLibrary::StyledButton(FStringView Label, EUIButton Type, FVector2 Size)
{
    const FUIButtonColors Colors = LUIStylesLibrary::GetButtonColors(LUILibrary::GetStyle(), Type);
    ImGui::PushStyleColor(ImGuiCol_Button, LUIImGuiLibrary::ToVec4(Colors.Fill));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, LUIImGuiLibrary::ToVec4(Colors.Hovered));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, LUIImGuiLibrary::ToVec4(Colors.Pressed));
    ImGui::PushStyleColor(ImGuiCol_Border, LUIImGuiLibrary::ToVec4(Colors.Border));
    ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(Colors.Text));
    const FString Text(Label);
    const bool bPressed = ImGui::Button(Text.GetCStr(), LUIImGuiLibrary::ToVec2(Size));
    ImGui::PopStyleColor(5);
    return bPressed;
}
