#include "UI/Libraries/LUIDrawLibrary.h"

#include "UI/Libraries/LUIGlyphsLibrary.h"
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

/** The parts of a menu row, in pixels at the normal size: the icon or mark at its left with the room after it, and the arrow of a submenu */
static constexpr float MenuIcon = 14.0f;
static constexpr float MenuGap = 7.0f;
static constexpr float MenuNoteGap = 18.0f;
static constexpr float MenuArrow = 11.0f;
static constexpr float BadgePadding = 5.0f;

/** The side of the box of a switch in a menu, and of the circle of a choice */
static constexpr float MenuBox = 12.0f;

float LUIDrawLibrary::GetMenuRowHeight()
{
    return LUILibrary::Scaled(LUILibrary::GetStyle().Metrics.MenuRowHeight) - ImGui::GetStyle().ItemSpacing.y;
}

bool LUIDrawLibrary::MenuRow(const FUIMenuRow& Row)
{
    // The row is as wide as its parts, so the menu grows to fit, and its highlight fills the menu
    const float Height = GetMenuRowHeight();
    const ImVec2 Start = ImGui::GetCursorScreenPos();
    const float Width = GetMenuRowWidth(Row);
    const float Right = Start.x + LMathLibrary::Max(ImGui::GetContentRegionAvail().x, Width);
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableRounding, ImGui::GetStyle().MenuItemRounding);
    ImGui::PushID(LUIImGuiLibrary::Begin(Row.Id), LUIImGuiLibrary::End(Row.Id));
    const ImGuiSelectableFlags Flags = static_cast<ImGuiSelectableFlags>(ImGuiSelectableFlags_SpanAvailWidth)
        | (Row.bEnabled ? ImGuiSelectableFlags_None : ImGuiSelectableFlags_Disabled) | (Row.bKeepsOpen ? ImGuiSelectableFlags_NoAutoClosePopups : ImGuiSelectableFlags_None);

    // With an icon in the place of its mark, a chosen row is filled
    const bool bFilled = Row.Icon != EUIIcon::None && Row.Mark != EUIMenuMark::None;
    const bool bChosen = ImGui::Selectable("##Row", bFilled, Flags, ImVec2(Width, Height));
    ImGui::PopID();
    ImGui::PopStyleVar();
    DrawMenuRow(*ImGui::GetWindowDrawList(), Row, Start, Right);
    return bChosen;
}

bool LUIDrawLibrary::BeginSubmenu(FStringView Label, bool bEnabled)
{
    // ImGui makes the row and the window, with its own text unseen; a row like all others is drawn over it
    FUIMenuRow Row;
    Row.Title = Label;
    Row.bEnabled = bEnabled;
    Row.bOpensMenu = true;
    ImGuiWindow& Window = *ImGui::GetCurrentWindow();
    const ImVec2 Start = Window.DC.CursorPos;
    const float Width = GetMenuRowWidth(Row);
    const float Right = Start.x + LMathLibrary::Max(ImGui::GetContentRegionAvail().x, Width);

    // A row of ImGui is as high as its text and the spacing around it
    const float Between = ImGui::GetStyle().ItemSpacing.y;
    const float Spacing = LUILibrary::Scaled(LUILibrary::GetStyle().Metrics.MenuRowHeight) - ImGui::GetTextLineHeight();
    const float Shift = LMathLibrary::Floor((Spacing - Between) * 0.5f);
    Window.DC.CursorPos.y += Shift;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, Spacing));
    ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(FColor::Transparent()));
    const FString Name(Label);
    const bool bOpen = ImGui::BeginMenu(Name.GetCStr(), bEnabled);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    Window.DC.CursorPos.y -= Shift;
    Window.DC.CursorMaxPos.x = LMathLibrary::Max(Window.DC.CursorMaxPos.x, Start.x + Width);
    DrawMenuRow(*Window.DrawList, Row, Start, Right);
    return bOpen;
}

float LUIDrawLibrary::GetMenuRowWidth(const FUIMenuRow& Row)
{
    float Width = LUILibrary::Scaled(MenuIcon + MenuGap) + LUILibrary::MeasureText(Row.Title);
    if (!Row.Badge.IsEmpty())
    {
        Width += LUILibrary::Scaled(MenuGap + BadgePadding * 2.0f) + LUILibrary::MeasureText(Row.Badge, EUIFont::Section);
    }
    if (!Row.Note.IsEmpty())
    {
        Width += LUILibrary::Scaled(MenuNoteGap) + LUILibrary::MeasureText(Row.Note, EUIFont::Small);
    }
    return Row.bOpensMenu ? Width + LUILibrary::Scaled(MenuNoteGap + MenuArrow) : Width;
}

void LUIDrawLibrary::DrawMenuRow(ImDrawList& DrawList, const FUIMenuRow& Row, ImVec2 Start, float Right)
{
    const FUIStyle& Style = LUILibrary::GetStyle();
    const FUIColors& Colors = Style.Colors;
    const float Middle = Start.y + GetMenuRowHeight() * 0.5f;
    const float IconSide = LUILibrary::Scaled(MenuIcon);
    const ImVec2 IconMiddle(Start.x + IconSide * 0.5f, Middle);
    const bool bMarked = Row.Mark != EUIMenuMark::None;
    const bool bFold = Row.Mark == EUIMenuMark::FoldOpen || Row.Mark == EUIMenuMark::FoldClosed;
    const ImU32 MarkColor = LUIImGuiLibrary::ToU32(Row.bEnabled ? Colors.Accent : Colors.TextQuiet);
    const auto DrawText = [&DrawList, Middle](float Left, FStringView Text, FColor Color)
    {
        DrawList.AddText(ImVec2(Left, LMathLibrary::Round(Middle - ImGui::GetTextLineHeight() * 0.5f)), LUIImGuiLibrary::ToU32(Color), LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text));
    };

    // The icon of the row, or its mark
    if (Row.Icon != EUIIcon::None)
    {
        LUIGlyphsLibrary::DrawIcon(DrawList, IconMiddle, Row.Icon, IconSide, bMarked ? MarkColor : LUIImGuiLibrary::ToU32(Row.bEnabled ? Colors.TextMuted : Colors.TextQuiet));
    }
    else if (Row.Mark == EUIMenuMark::Check)
    {
        LUIGlyphsLibrary::DrawIcon(DrawList, IconMiddle, EUIIcon::Check, IconSide, MarkColor);
    }
    else if (Row.Mark == EUIMenuMark::SwitchOn || Row.Mark == EUIMenuMark::SwitchOff)
    {
        // A little lower than the row's middle, where the middle of the small letters is
        const float Half = LMathLibrary::Floor(LUILibrary::Scaled(MenuBox) * 0.5f);
        const ImVec2 Center(LMathLibrary::Round(IconMiddle.x), LMathLibrary::Round(IconMiddle.y + LUILibrary::Scaled(1.0f)));
        const ImVec2 Min(Center.x - Half, Center.y - Half);
        const ImVec2 Max(Center.x + Half, Center.y + Half);
        const float Rounding = LUILibrary::Scaled(3.0f);
        if (Row.Mark == EUIMenuMark::SwitchOn)
        {
            DrawList.AddRectFilled(Min, Max, MarkColor, Rounding);
            LUIGlyphsLibrary::DrawIcon(DrawList, Center, EUIIcon::Check, Half * 2.0f - LUILibrary::Scaled(2.0f), LUIImGuiLibrary::ToU32(FColor::White()));
        }
        else
        {
            DrawList.AddRect(Min, Max, LUIImGuiLibrary::ToU32(Colors.TextQuiet), Rounding);
        }
    }
    else if (Row.Mark == EUIMenuMark::ChoiceOn || Row.Mark == EUIMenuMark::ChoiceOff)
    {
        const ImVec2 Center(LMathLibrary::Round(IconMiddle.x), LMathLibrary::Round(IconMiddle.y + LUILibrary::Scaled(1.0f)));
        const float Radius = LUILibrary::Scaled(MenuBox) * 0.5f;
        const bool bOn = Row.Mark == EUIMenuMark::ChoiceOn;
        DrawList.AddCircle(Center, Radius, bOn ? MarkColor : LUIImGuiLibrary::ToU32(Colors.TextQuiet));
        if (bOn)
        {
            DrawList.AddCircleFilled(Center, Radius * 0.55f, MarkColor);
        }
    }
    else if (bFold)
    {
        const FUIIcon Arrow = Row.Mark == EUIMenuMark::FoldOpen ? EUIIcon::ChevronDown : EUIIcon::ChevronRight;
        LUIGlyphsLibrary::DrawIcon(DrawList, IconMiddle, Arrow, LUILibrary::Scaled(MenuArrow), LUIImGuiLibrary::ToU32(Colors.TextMuted));
    }
    else if (Row.Mark == EUIMenuMark::Dot)
    {
        DrawList.AddCircleFilled(IconMiddle, LUILibrary::Scaled(3.0f), MarkColor);
    }
    const float TitleLeft = Start.x + LUILibrary::Scaled(MenuIcon + MenuGap);
    DrawText(TitleLeft, Row.Title, Row.bEnabled ? LUIStylesLibrary::GetToneColor(Style, Row.Tone) : Colors.TextQuiet);
    if (!Row.Badge.IsEmpty())
    {
        // A small purple tag after the title, such as the mark of an item that a module added
        const float Left = TitleLeft + LUILibrary::MeasureText(Row.Title) + LUILibrary::Scaled(MenuGap);
        const MUIFontScope Scope(EUIFont::Section);
        const float HalfHeight = ImGui::GetTextLineHeight() * 0.5f + LUILibrary::Scaled(1.0f);
        const float Width = LUILibrary::MeasureText(Row.Badge, EUIFont::Section) + LUILibrary::Scaled(BadgePadding * 2.0f);
        const FUIChipColors Chip = LUIStylesLibrary::GetChipColors(Style, EUITone::Special);
        DrawList.AddRectFilled(ImVec2(Left, Middle - HalfHeight), ImVec2(Left + Width, Middle + HalfHeight), LUIImGuiLibrary::ToU32(Chip.Background), LUILibrary::Scaled(3.0f));
        DrawText(Left + LUILibrary::Scaled(BadgePadding), Row.Badge, Row.bEnabled ? Chip.Text : Colors.TextQuiet);
    }
    if (!Row.Note.IsEmpty())
    {
        const MUIFontScope Scope(EUIFont::Small);
        DrawText(Right - LUILibrary::MeasureText(Row.Note, EUIFont::Small), Row.Note, bFold ? Colors.ChipAccentText : Colors.TextFaint);
    }
    if (Row.bOpensMenu)
    {
        const float Side = LUILibrary::Scaled(MenuArrow);
        LUIGlyphsLibrary::DrawIcon(DrawList, ImVec2(Right - Side * 0.5f, Middle), EUIIcon::ChevronRight, Side, LUIImGuiLibrary::ToU32(Row.bEnabled ? Colors.TextMuted : Colors.TextQuiet));
    }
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
