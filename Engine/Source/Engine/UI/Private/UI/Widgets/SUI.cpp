#include "UI/Widgets/SUI.h"

#include "UI/Library/FUIImGui.h"
#include "UI/Library/FUIStyles.h"
#include "UI/MUIContext.h"
#include "UI/MUIIcons.h"
#include "UI/Widgets/FUIRecordScope.h"
#include "UI/Widgets/SUIDraw.h"
#include "UI/Widgets/SUIGlyphs.h"

#include <imgui_internal.h>

void SUI::Text(FStringView Text, EUITone Tone, FUISite Site)
{
    const FUIRecordScope Record("Text", Text, "Text, TextSize", Site);
    SUIDraw::ColoredText(Text, FUIStyles::GetToneColor(GetStyle(), Tone));
}

void SUI::TextWrapped(FStringView Text, EUITone Tone, FUISite Site)
{
    const FUIRecordScope Record("Text", Text, "Text, TextSize", Site);
    ImGui::PushTextWrapPos(0.0f);
    SUIDraw::ColoredText(Text, FUIStyles::GetToneColor(GetStyle(), Tone));
    ImGui::PopTextWrapPos();
}

void SUI::TextMono(FStringView Text, EUITone Tone, FUISite Site)
{
    TextInFont(Text, EUIFont::Mono, Tone, Site);
}

void SUI::TextInFont(FStringView Text, EUIFont Font, EUITone Tone, FUISite Site)
{
    const FUIRecordScope Record("Text", Text, "Text, TextSize", Site);
    ColoredTextInFont(Text, Font, FUIStyles::GetToneColor(GetStyle(), Tone));
}

void SUI::ColoredTextInFont(FStringView Text, EUIFont Font, FColor Color)
{
    // On a field-aligned line, other-size text keeps the line's middle
    const float LineFontSize = ImGui::GetFontSize();
    const SUIFontScope Scope(Font);
    ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    const float LineOffset = Window->DC.CurrLineTextBaseOffset;
    if (LineOffset > 0.0f)
    {
        Window->DC.CurrLineTextBaseOffset = LineOffset + (LineFontSize - ImGui::GetFontSize()) * 0.5f;
    }
    SUIDraw::ColoredText(Text, Color);
    if (LineOffset > 0.0f)
    {
        Window->DC.PrevLineTextBaseOffset = LineOffset;
    }
}

bool SUI::Link(FStringView Text, EUIFont Font, FUISite Site)
{
    const FUIRecordScope Record("Link", Text, "TextCode, Text, TextSize", Site);
    const FUIColors& Colors = GetStyle().Colors;

    // The hover is known before the text is drawn, so the text brightens in the same frame
    bool bHovered = false;
    {
        const SUIFontScope Scope(Font);
        const ImVec2 Min = ImGui::GetCursorScreenPos();
        const ImVec2 Size = ImGui::CalcTextSize(FUIImGui::Begin(Text), FUIImGui::End(Text));

        // In a row that can be selected, the row takes the press first, and the link still counts it
        const bool bPressed = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        const ImGuiHoveredFlags Flags = bPressed ? ImGuiHoveredFlags_AllowWhenBlockedByActiveItem : ImGuiHoveredFlags_None;
        bHovered = ImGui::IsWindowHovered(Flags) && ImGui::IsMouseHoveringRect(Min, ImVec2(Min.x + Size.x, Min.y + Size.y));
    }
    ColoredTextInFont(Text, Font, bHovered ? Colors.Text : Colors.TextCode);
    if (!bHovered)
    {
        return false;
    }
    const ImVec2 Min = ImGui::GetItemRectMin();
    const ImVec2 Max = ImGui::GetItemRectMax();
    ImGui::GetWindowDrawList()->AddLine(ImVec2(Min.x, Max.y - 1.0f), ImVec2(Max.x, Max.y - 1.0f), FUIImGui::ToU32(Colors.Text));
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return ImGui::IsMouseClicked(ImGuiMouseButton_Left);
}

void SUI::Title(FStringView Text, FUISite Site)
{
    const FUIRecordScope Record("Title", Text, "Text, TitleSize", Site);
    TextInFont(Text, EUIFont::Title);
}

void SUI::Heading(FStringView Text, FUISite Site)
{
    const FUIRecordScope Record("Heading", Text, "Text, TextSize", Site);
    TextInFont(Text, EUIFont::Strong);
}

void SUI::TextClipped(FStringView Text, float Width, EUITone Tone, FUISite Site)
{
    if (ImGui::CalcTextSize(FUIImGui::Begin(Text), FUIImGui::End(Text)).x <= Width)
    {
        SUI::Text(Text, Tone, Site);
        return;
    }

    // Drop whole characters from the end until the text and the ellipsis fit
    static constexpr FStringView Ellipsis = "…";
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
    SUI::Text(FString::Format("{}{}", Text.Left(Length), Ellipsis), Tone, Site);
    SUI::Tooltip(Text);
}

void SUI::SectionLabel(FStringView Text, FUISite Site)
{
    const FUIRecordScope Record("SectionLabel", Text, "TextFaint, SectionSize", Site);
    TextInFont(FString(Text).ToUpper(), EUIFont::Section, EUITone::Faint);
}

void SUI::Icon(FUIIcon Icon, EUITone Tone)
{
    SUI::Icon(Icon, FUIStyles::GetToneColor(GetStyle(), Tone));
}

void SUI::Icon(FUIIcon Icon, FColor Color)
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
    SUIGlyphs::DrawCentered(*Window->DrawList, ImVec2(Start.x + Size.x * 0.5f, Start.y + ImGui::GetFontSize() * 0.5f), Glyph,
        ImGui::GetColorU32(FUIImGui::ToVec4(Color)));
}

void SUI::Message(EUITone Tone, FStringView Text)
{
    const FColor Color = FUIStyles::GetToneColor(GetStyle(), Tone);
    SUIDraw::ColoredText(IconText(FUIStyles::GetMessageIcon(Tone)), Color);
    ImGui::SameLine(0.0f, Scaled(6.0f));
    ImGui::PushTextWrapPos(0.0f);
    SUIDraw::ColoredText(Text, Tone == EUITone::Normal ? Color : FColor::Lerp(Color, GetStyle().Colors.Text, 0.35f));
    ImGui::PopTextWrapPos();
}

void SUI::Badge(FStringView Text, EUITone Tone, FUISite Site)
{
    const FUIRecordScope Record("Badge", Text, "ChipNeutral, ChipNeutralText, SmallSize", Site);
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

FString SUI::IconText(FUIIcon Icon)
{
    if (Icon.IsNone() || !HasContext())
    {
        return FString();
    }

    // Every icon is in the Basic Multilingual Plane, so its UTF-8 form has three bytes
    const uint32 Code = MUIContext::GetCurrent().GetIcons().FindCharacter(Icon);
    const char Bytes[3] = {
        static_cast<char>(0xE0 | (Code >> 12)),
        static_cast<char>(0x80 | ((Code >> 6) & 0x3F)),
        static_cast<char>(0x80 | (Code & 0x3F)),
    };
    return FString(FStringView(Bytes, 3));
}

FString SUI::IconLabel(FUIIcon Icon, FStringView Label)
{
    return Icon.IsNone() ? FString(Label) : FString::Format("{}  {}", IconText(Icon), Label);
}

bool SUI::HasContext()
{
    return ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().UserData != nullptr;
}

const FUIStyle& SUI::GetStyle()
{
    static const FUIStyle Default;
    return HasContext() ? MUIContext::GetCurrent().GetStyle() : Default;
}

void SUI::BeginDisabled(bool bDisabled)
{
    ImGui::BeginDisabled(bDisabled);
}

void SUI::EndDisabled()
{
    ImGui::EndDisabled();
}

void SUI::PushFont(EUIFont Font, float Scale)
{
    const MUIContext& Context = MUIContext::GetCurrent();
    ImGui::PushFont(Context.GetFont(Font), Context.GetFontSize(Font) * Scale);
}

void SUI::PopFont()
{
    ImGui::PopFont();
}

void SUI::PushZoom(float Zoom)
{
    MUIContext& Context = MUIContext::GetCurrent();
    const float Change = Zoom / Context.GetZoom();
    const ImGuiStyle& Style = ImGui::GetStyle();
    const auto Scale = [Change](ImVec2 Size)
    {
        return ImVec2(Size.x * Change, Size.y * Change);
    };
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, Scale(Style.FramePadding));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, Style.FrameRounding * Change);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, Scale(Style.ItemSpacing));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, Scale(Style.ItemInnerSpacing));
    ImGui::PushFont(nullptr, Style.FontSizeBase * Change);
    Context.PushZoom(Zoom);
}

void SUI::PopZoom()
{
    MUIContext::GetCurrent().PopZoom();
    ImGui::PopFont();
    ImGui::PopStyleVar(4);
}

SUIPlacedScope::SUIPlacedScope(FVector2 Place, float Zoom)
{
    const ImGuiWindowTempData& Layout = ImGui::GetCurrentWindow()->DC;
    Cursor = FUIImGui::FromVec2(Layout.CursorPos);
    CursorBefore = FUIImGui::FromVec2(Layout.CursorPosPrevLine);
    CursorMost = FUIImGui::FromVec2(Layout.CursorMaxPos);
    Line = FUIImGui::FromVec2(Layout.CurrLineSize);
    LineBefore = FUIImGui::FromVec2(Layout.PrevLineSize);
    SUI::PushZoom(Zoom);
    SUI::PushFont(EUIFont::Text);
    ImGui::SetCursorScreenPos(FUIImGui::ToVec2(Place));
}

SUIPlacedScope::~SUIPlacedScope()
{
    SUI::PopFont();
    SUI::PopZoom();
    ImGuiWindowTempData& Layout = ImGui::GetCurrentWindow()->DC;
    Layout.CursorPos = FUIImGui::ToVec2(Cursor);
    Layout.CursorPosPrevLine = FUIImGui::ToVec2(CursorBefore);
    Layout.CursorMaxPos = FUIImGui::ToVec2(CursorMost);
    Layout.CurrLineSize = FUIImGui::ToVec2(Line);
    Layout.PrevLineSize = FUIImGui::ToVec2(LineBefore);
    Layout.IsSetPos = false;
}

SUIFontScope::SUIFontScope(EUIFont Font)
{
    SUI::PushFont(Font);
}

SUIFontScope::SUIFontScope(EUIFont Font, float Scale)
{
    SUI::PushFont(Font, Scale);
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

#if !ENGINE_BUILD_SHIPPING
MUIWidgetRecorder* SUI::FindRecording()
{
    MUIContext* const Context = MUIContext::FindCurrent();
    return Context != nullptr && Context->GetRecorder().IsRecording() ? &Context->GetRecorder() : nullptr;
}
#endif

void SUI::BeginRecordedContainer(FStringView Type, FStringView Id, FStringView Tokens, FUISite Site, FVector2 Min, FVector2 Max)
{
    if (MUIWidgetRecorder* const Recorder = FindRecording())
    {
        Recorder->BeginContainer(Type, Id, Tokens, Site, Min, Max);
    }
}

void SUI::BeginRecordedWindow(FStringView Type, FStringView Id, FStringView Tokens, FUISite Site)
{
    const ImVec2 Position = ImGui::GetWindowPos();
    const ImVec2 Size = ImGui::GetWindowSize();
    if (MUIWidgetRecorder* const Recorder = FindRecording())
    {
        // A window that is no child of another, such as a menu, is a window of its own
        const bool bOwnWindow = (ImGui::GetCurrentWindowRead()->Flags & ImGuiWindowFlags_ChildWindow) == 0;
        Recorder->BeginContainer(Type, Id, Tokens, Site, FUIImGui::FromVec2(Position), FVector2(Position.x + Size.x, Position.y + Size.y), bOwnWindow);
    }
}

void SUI::EndRecordedContainer()
{
    if (MUIWidgetRecorder* const Recorder = FindRecording())
    {
        Recorder->EndContainer();
    }
}
