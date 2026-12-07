#include "UI/Widgets/SUIDraw.h"

#include "Misc/Library/FMemory.h"
#include "UI/Library/FUIImGui.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"

#include <imgui_internal.h>

ImGuiKey SUIDraw::FindKey(FStringView Name)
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

FColor SUIDraw::SurfaceColor(const FUIColors& Colors, EUISurface Surface)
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

void SUIDraw::Chip(FStringView Text, const FUIChipColors& Colors, float Rounding)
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

bool SUIDraw::MenuRow(FStringView Id, EUIMenuMark Mark, FStringView Title, FStringView Note, bool bEnabled, EUITone Tone)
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
    if (Mark == EUIMenuMark::Check)
    {
        const FString Glyph = SUI::IconText(EUIIcon::Check);
        const ImVec2 GlyphSize = ImGui::CalcTextSize(Glyph.GetCStr());
        DrawList->AddText(ImVec2(Start.x + (MarkWidth - GlyphSize.x) * 0.5f, Middle - GlyphSize.y * 0.5f), AccentColor, Glyph.GetCStr());
    }
    else if (Mark == EUIMenuMark::Dot)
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

void SUIDraw::MenuSection(FStringView Text)
{
    ImGui::Dummy(ImVec2(0.0f, SUI::Scaled(2.0f)));

    SUI::SectionLabel(Text);
}

void SUIDraw::ColoredText(FStringView Text, FColor Color)
{
    ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(Color));
    ImGui::TextUnformatted(FUIImGui::Begin(Text), FUIImGui::End(Text));
    ImGui::PopStyleColor();
}

EUIIcon SUIDraw::MessageIcon(EUITone Tone)
{
    switch (Tone)
    {
    case EUITone::Error:   return EUIIcon::Error;
    case EUITone::Warning: return EUIIcon::Warning;
    case EUITone::Ok:      return EUIIcon::Success;
    default:               return EUIIcon::Info;
    }
}

FUIButtonColors SUIDraw::GetButtonColors(EUIButton Kind)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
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

bool SUIDraw::StyledButton(FStringView Label, EUIButton Kind, FVector2 Size)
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

FUITextBuffer SUIDraw::ToTextBuffer(FStringView Text)
{
    FUITextBuffer Buffer;
    const int32 Length = FMath::Min(Text.Len(), Buffer.Num() - 1);
    FMemory::Copy(Buffer.GetData(), Text.GetData(), static_cast<size_t>(Length));
    Buffer[Length] = '\0';
    return Buffer;
}
