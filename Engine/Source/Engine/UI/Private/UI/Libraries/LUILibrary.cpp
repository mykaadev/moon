#include "UI/Libraries/LUILibrary.h"

#include "UI/Libraries/LUIDrawLibrary.h"
#include "UI/Libraries/LUIGlyphsLibrary.h"
#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Objects/MUIIcons.h"
#include "UI/Types/FUIRecordScope.h"

#include <imgui_internal.h>

void LUILibrary::Text(FStringView Text, EUITone Tone, FUISite Site)
{
    const FUIRecordScope Record("Text", Text, "Text, TextSize", Site);
    LUIDrawLibrary::ColoredText(Text, LUIStylesLibrary::GetToneColor(GetStyle(), Tone));
}

void LUILibrary::TextWrapped(FStringView Text, EUITone Tone, FUISite Site)
{
    const FUIRecordScope Record("Text", Text, "Text, TextSize", Site);
    ImGui::PushTextWrapPos(0.0f);
    LUIDrawLibrary::ColoredText(Text, LUIStylesLibrary::GetToneColor(GetStyle(), Tone));
    ImGui::PopTextWrapPos();
}

void LUILibrary::TextMono(FStringView Text, EUITone Tone, FUISite Site)
{
    TextInFont(Text, EUIFont::Mono, Tone, Site);
}

void LUILibrary::TextInFont(FStringView Text, EUIFont Font, EUITone Tone, FUISite Site)
{
    const FUIRecordScope Record("Text", Text, "Text, TextSize", Site);
    ColoredTextInFont(Text, Font, LUIStylesLibrary::GetToneColor(GetStyle(), Tone));
}

void LUILibrary::ColoredTextInFont(FStringView Text, EUIFont Font, FColor Color)
{
    // On a field-aligned line, other-size text keeps the line's middle
    const float LineFontSize = ImGui::GetFontSize();
    const MUIFontScope Scope(Font);
    ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    const float LineOffset = Window->DC.CurrLineTextBaseOffset;
    if (LineOffset > 0.0f)
    {
        Window->DC.CurrLineTextBaseOffset = LineOffset + (LineFontSize - ImGui::GetFontSize()) * 0.5f;
    }
    LUIDrawLibrary::ColoredText(Text, Color);
    if (LineOffset > 0.0f)
    {
        Window->DC.PrevLineTextBaseOffset = LineOffset;
    }
}

bool LUILibrary::Link(FStringView Text, EUIFont Font, FUISite Site)
{
    const FUIRecordScope Record("Link", Text, "TextCode, Text, TextSize", Site);
    const FUIColors& Colors = GetStyle().Colors;

    // The hover is known before the text is drawn, so the text brightens in the same frame
    bool bHovered = false;
    {
        const MUIFontScope Scope(Font);
        const ImVec2 Min = ImGui::GetCursorScreenPos();
        const ImVec2 Size = ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text));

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
    ImGui::GetWindowDrawList()->AddLine(ImVec2(Min.x, Max.y - 1.0f), ImVec2(Max.x, Max.y - 1.0f), LUIImGuiLibrary::ToU32(Colors.Text));
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return ImGui::IsMouseClicked(ImGuiMouseButton_Left);
}

void LUILibrary::Title(FStringView Text, FUISite Site)
{
    const FUIRecordScope Record("Title", Text, "Text, TitleSize", Site);
    TextInFont(Text, EUIFont::Title);
}

void LUILibrary::Heading(FStringView Text, FUISite Site)
{
    const FUIRecordScope Record("Heading", Text, "Text, TextSize", Site);
    TextInFont(Text, EUIFont::Strong);
}

void LUILibrary::TextClipped(FStringView Text, float Width, EUITone Tone, FUISite Site)
{
    if (ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text)).x <= Width)
    {
        LUILibrary::Text(Text, Tone, Site);
        return;
    }

    // Drop whole characters from the end until the text and the ellipsis fit
    static constexpr FStringView Ellipsis = "…";
    const float EllipsisWidth = ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Ellipsis), LUIImGuiLibrary::End(Ellipsis)).x;
    int32 Length = Text.Len();
    while (Length > 0)
    {
        --Length;
        while (Length > 0 && (static_cast<uint8>(Text[Length]) & 0xC0) == 0x80)
        {
            --Length;
        }
        const FStringView Part = Text.Left(Length);
        if (ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Part), LUIImGuiLibrary::End(Part)).x + EllipsisWidth <= Width)
        {
            break;
        }
    }
    LUILibrary::Text(FString::Format("{}{}", Text.Left(Length), Ellipsis), Tone, Site);
    LUILibrary::Tooltip(Text);
}

void LUILibrary::SectionLabel(FStringView Text, FUISite Site)
{
    const FUIRecordScope Record("SectionLabel", Text, "TextFaint, SectionSize", Site);
    TextInFont(FString(Text).ToUpper(), EUIFont::Section, EUITone::Faint);
}

void LUILibrary::Icon(FUIIcon Icon, EUITone Tone)
{
    LUILibrary::Icon(Icon, LUIStylesLibrary::GetToneColor(GetStyle(), Tone));
}

void LUILibrary::Icon(FUIIcon Icon, FColor Color)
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
    LUIGlyphsLibrary::DrawCentered(*Window->DrawList, ImVec2(Start.x + Size.x * 0.5f, Start.y + ImGui::GetFontSize() * 0.5f), Glyph,
        ImGui::GetColorU32(LUIImGuiLibrary::ToVec4(Color)));
}

void LUILibrary::Message(EUITone Tone, FStringView Text)
{
    const FColor Color = LUIStylesLibrary::GetToneColor(GetStyle(), Tone);
    LUIDrawLibrary::ColoredText(IconText(LUIStylesLibrary::GetMessageIcon(Tone)), Color);
    ImGui::SameLine(0.0f, Scaled(6.0f));
    ImGui::PushTextWrapPos(0.0f);
    LUIDrawLibrary::ColoredText(Text, Tone == EUITone::Normal ? Color : FColor::Lerp(Color, GetStyle().Colors.Text, 0.35f));
    ImGui::PopTextWrapPos();
}

void LUILibrary::Badge(FStringView Text, EUITone Tone, FUISite Site)
{
    const FUIRecordScope Record("Badge", Text, "ChipNeutral, ChipNeutralText, SmallSize", Site);
    // A status pill: the designed fill and text of its tone, fully rounded
    LUIDrawLibrary::Chip(Text, LUIStylesLibrary::GetChipColors(GetStyle(), Tone), 0.5f);
}

void LUILibrary::Image(uint64 TextureId, FVector2 Size)
{
    ImGui::Image(ImTextureRef(static_cast<ImTextureID>(TextureId)), LUIImGuiLibrary::ToVec2(Size));
}

void LUILibrary::Swatch(FColor Color)
{
    // Centered on the text of the line, which may sit lower when the line holds framed widgets
    const float Size = Scaled(8.0f);
    const ImVec2 Start = ImGui::GetCursorScreenPos();
    const float Top = Start.y + ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset + (ImGui::GetTextLineHeight() - Size) * 0.5f;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(Start.x, Top), ImVec2(Start.x + Size, Top + Size), LUIImGuiLibrary::ToU32(Color), Scaled(2.0f));
    ImGui::Dummy(ImVec2(Size, ImGui::GetTextLineHeight()));
}

void LUILibrary::Dot(FColor Color)
{
    const float Size = Scaled(7.0f);
    const ImVec2 Start = ImGui::GetCursorScreenPos();
    const float Middle = Start.y + ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset + ImGui::GetTextLineHeight() * 0.5f;
    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(Start.x + Size * 0.5f, Middle), Size * 0.5f, LUIImGuiLibrary::ToU32(Color));
    ImGui::Dummy(ImVec2(Size, ImGui::GetTextLineHeight()));
}

void LUILibrary::TagOnLastItem(FStringView Text, EUITone Tone)
{
    const FUIChipColors Chip = LUIStylesLibrary::GetChipColors(GetStyle(), Tone);
    const MUIFontScope Scope(EUIFont::Section);
    const ImVec2 TextSize = ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text));
    const ImVec2 Padding(Scaled(5.0f), Scaled(1.0f));
    const ImVec2 ItemMin = ImGui::GetItemRectMin();
    const ImVec2 ItemMax = ImGui::GetItemRectMax();
    const ImVec2 Max(ItemMax.x - Scaled(8.0f), (ItemMin.y + ItemMax.y + TextSize.y) * 0.5f + Padding.y);
    const ImVec2 Min(Max.x - TextSize.x - Padding.x * 2.0f, Max.y - TextSize.y - Padding.y * 2.0f);
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->AddRectFilled(Min, Max, LUIImGuiLibrary::ToU32(Chip.Background), Scaled(3.0f));
    DrawList->AddText(ImVec2(Min.x + Padding.x, Min.y + Padding.y), LUIImGuiLibrary::ToU32(Chip.Text), LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text));
}

void LUILibrary::Tag(FStringView Text, EUITone Tone)
{
    LUIDrawLibrary::Chip(Text, LUIStylesLibrary::GetChipColors(GetStyle(), Tone), Scaled(3.0f));
}

void LUILibrary::InitialsTile(FStringView Initials, FColor Color, float Size)
{
    const float Pixels = Scaled(Size);
    const ImVec2 Min = ImGui::GetCursorScreenPos();
    const ImVec2 Max(Min.x + Pixels, Min.y + Pixels);
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->AddRectFilled(Min, Max, LUIImGuiLibrary::ToU32(Color), Scaled(4.0f));

    const MUIFontScope Scope(EUIFont::Strong);
    const ImVec2 TextSize = ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Initials), LUIImGuiLibrary::End(Initials));
    const ImVec2 TextPosition(Min.x + (Pixels - TextSize.x) * 0.5f, Min.y + (Pixels - TextSize.y) * 0.5f);
    DrawList->AddText(TextPosition, LUIImGuiLibrary::ToU32(GetStyle().Colors.Text), LUIImGuiLibrary::Begin(Initials), LUIImGuiLibrary::End(Initials));
    ImGui::Dummy(ImVec2(Pixels, Pixels));
}

FString LUILibrary::IconText(FUIIcon Icon)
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

FString LUILibrary::IconLabel(FUIIcon Icon, FStringView Label)
{
    return Icon.IsNone() ? FString(Label) : FString::Format("{}  {}", IconText(Icon), Label);
}

bool LUILibrary::HasContext()
{
    return ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().UserData != nullptr;
}

const FUIStyle& LUILibrary::GetStyle()
{
    static const FUIStyle Default;
    return HasContext() ? MUIContext::GetCurrent().GetStyle() : Default;
}

void LUILibrary::BeginDisabled(bool bDisabled)
{
    ImGui::BeginDisabled(bDisabled);
}

void LUILibrary::EndDisabled()
{
    ImGui::EndDisabled();
}

void LUILibrary::PushFont(EUIFont Font, float Scale)
{
    const MUIContext& Context = MUIContext::GetCurrent();
    ImGui::PushFont(Context.GetFont(Font), Context.GetFontSize(Font) * Scale);
}

void LUILibrary::PopFont()
{
    ImGui::PopFont();
}

void LUILibrary::PushZoom(float Zoom)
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

void LUILibrary::PopZoom()
{
    MUIContext::GetCurrent().PopZoom();
    ImGui::PopFont();
    ImGui::PopStyleVar(4);
}

MUIPlacedScope::MUIPlacedScope(FVector2 Place, float Zoom)
{
    const ImGuiWindowTempData& Layout = ImGui::GetCurrentWindow()->DC;
    Cursor = LUIImGuiLibrary::FromVec2(Layout.CursorPos);
    CursorBefore = LUIImGuiLibrary::FromVec2(Layout.CursorPosPrevLine);
    CursorMost = LUIImGuiLibrary::FromVec2(Layout.CursorMaxPos);
    Line = LUIImGuiLibrary::FromVec2(Layout.CurrLineSize);
    LineBefore = LUIImGuiLibrary::FromVec2(Layout.PrevLineSize);
    LUILibrary::PushZoom(Zoom);
    LUILibrary::PushFont(EUIFont::Text);
    ImGui::SetCursorScreenPos(LUIImGuiLibrary::ToVec2(Place));
}

MUIPlacedScope::~MUIPlacedScope()
{
    LUILibrary::PopFont();
    LUILibrary::PopZoom();
    ImGuiWindowTempData& Layout = ImGui::GetCurrentWindow()->DC;
    Layout.CursorPos = LUIImGuiLibrary::ToVec2(Cursor);
    Layout.CursorPosPrevLine = LUIImGuiLibrary::ToVec2(CursorBefore);
    Layout.CursorMaxPos = LUIImGuiLibrary::ToVec2(CursorMost);
    Layout.CurrLineSize = LUIImGuiLibrary::ToVec2(Line);
    Layout.PrevLineSize = LUIImGuiLibrary::ToVec2(LineBefore);
    Layout.IsSetPos = false;
}

MUIFontScope::MUIFontScope(EUIFont Font)
{
    LUILibrary::PushFont(Font);
}

MUIFontScope::MUIFontScope(EUIFont Font, float Scale)
{
    LUILibrary::PushFont(Font, Scale);
}

MUIFontScope::~MUIFontScope()
{
    LUILibrary::PopFont();
}

MUIIdScope::MUIIdScope(FStringView Id)
{
    ImGui::PushID(LUIImGuiLibrary::Begin(Id), LUIImGuiLibrary::End(Id));
}

MUIIdScope::~MUIIdScope()
{
    ImGui::PopID();
}

MUIDisabledScope::MUIDisabledScope(bool bDisabled)
{
    LUILibrary::BeginDisabled(bDisabled);
}

MUIDisabledScope::~MUIDisabledScope()
{
    LUILibrary::EndDisabled();
}

#if !ENGINE_BUILD_SHIPPING
MUIWidgetRecorder* LUILibrary::FindRecording()
{
    MUIContext* const Context = MUIContext::FindCurrent();
    return Context != nullptr && Context->GetRecorder().IsRecording() ? &Context->GetRecorder() : nullptr;
}
#endif

void LUILibrary::BeginRecordedContainer(FStringView Type, FStringView Id, FStringView Tokens, FUISite Site, FVector2 Min, FVector2 Max)
{
    if (MUIWidgetRecorder* const Recorder = FindRecording())
    {
        Recorder->BeginContainer(Type, Id, Tokens, Site, Min, Max);
    }
}

void LUILibrary::BeginRecordedWindow(FStringView Type, FStringView Id, FStringView Tokens, FUISite Site)
{
    const ImVec2 Position = ImGui::GetWindowPos();
    const ImVec2 Size = ImGui::GetWindowSize();
    if (MUIWidgetRecorder* const Recorder = FindRecording())
    {
        // A window that is no child of another, such as a menu, is a window of its own
        const bool bOwnWindow = (ImGui::GetCurrentWindowRead()->Flags & ImGuiWindowFlags_ChildWindow) == 0;
        Recorder->BeginContainer(Type, Id, Tokens, Site, LUIImGuiLibrary::FromVec2(Position), FVector2(Position.x + Size.x, Position.y + Size.y), bOwnWindow);
    }
}

void LUILibrary::EndRecordedContainer()
{
    if (MUIWidgetRecorder* const Recorder = FindRecording())
    {
        Recorder->EndContainer();
    }
}
