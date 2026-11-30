#include "UI/UI.h"

#include "UI/UIContext.h"
#include "UIImGui.h"

#include <cfloat>
#include <cstring>

// The longest text a text field holds, in bytes
static constexpr int32 MaxTextFieldLength = 1023;

// Colors and sizes that several widgets share
class FUIDraw final
{
public: // Functions
    FUIDraw() = delete;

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

void FUI::Text(FStringView Text, EUITone Tone)
{
    FUIDraw::ColoredText(Text, GetStyle().GetToneColor(Tone));
}

void FUI::TextWrapped(FStringView Text, EUITone Tone)
{
    ImGui::PushTextWrapPos(0.0f);
    FUIDraw::ColoredText(Text, GetStyle().GetToneColor(Tone));
    ImGui::PopTextWrapPos();
}

void FUI::TextMono(FStringView Text, EUITone Tone)
{
    TextInFont(Text, EUIFont::Mono, Tone);
}

void FUI::TextInFont(FStringView Text, EUIFont Font, EUITone Tone)
{
    const FUIFontScope Scope(Font);
    FUIDraw::ColoredText(Text, GetStyle().GetToneColor(Tone));
}

void FUI::Title(FStringView Text)
{
    TextInFont(Text, EUIFont::Title);
}

void FUI::Heading(FStringView Text)
{
    TextInFont(Text, EUIFont::Strong);
}

void FUI::SectionLabel(FStringView Text)
{
    TextInFont(FString(Text).ToUpper(), EUIFont::Section, EUITone::Faint);
}

void FUI::Icon(EUIIcon Icon, EUITone Tone)
{
    FUIDraw::ColoredText(IconText(Icon), GetStyle().GetToneColor(Tone));
}

void FUI::Message(EUITone Tone, FStringView Text)
{
    const FColor Color = GetStyle().GetToneColor(Tone);
    FUIDraw::ColoredText(IconText(FUIDraw::MessageIcon(Tone)), Color);
    ImGui::SameLine(0.0f, Scaled(6.0f));
    ImGui::PushTextWrapPos(0.0f);
    FUIDraw::ColoredText(Text, Tone == EUITone::Normal ? Color : FColor::Lerp(Color, GetStyle().Colors.Text, 0.35f));
    ImGui::PopTextWrapPos();
}

void FUI::Badge(FStringView Text, EUITone Tone)
{
    const FUIFontScope Scope(EUIFont::Strong);
    const FColor Color = GetStyle().GetToneColor(Tone);
    const ImVec2 TextSize = ImGui::CalcTextSize(FUIImGui::Begin(Text), FUIImGui::End(Text));
    const ImVec2 Padding(Scaled(7.0f), Scaled(1.0f));
    const ImVec2 Size(TextSize.x + Padding.x * 2.0f, TextSize.y + Padding.y * 2.0f);
    const ImVec2 Min = ImGui::GetCursorScreenPos();
    const ImVec2 Max(Min.x + Size.x, Min.y + Size.y);

    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(Color.WithAlpha(40)), Size.y * 0.5f);
    DrawList->AddText(ImVec2(Min.x + Padding.x, Min.y + Padding.y), FUIImGui::ToU32(Color), FUIImGui::Begin(Text), FUIImGui::End(Text));
    ImGui::Dummy(Size);
}

void FUI::InitialsTile(FStringView Initials, FColor Color, float Size)
{
    const float Pixels = Scaled(Size);
    const ImVec2 Min = ImGui::GetCursorScreenPos();
    const ImVec2 Max(Min.x + Pixels, Min.y + Pixels);
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(Color), Scaled(4.0f));

    const FUIFontScope Scope(EUIFont::Strong);
    const ImVec2 TextSize = ImGui::CalcTextSize(FUIImGui::Begin(Initials), FUIImGui::End(Initials));
    const ImVec2 TextPosition(Min.x + (Pixels - TextSize.x) * 0.5f, Min.y + (Pixels - TextSize.y) * 0.5f);
    DrawList->AddText(TextPosition, FUIImGui::ToU32(GetStyle().Colors.Text), FUIImGui::Begin(Initials), FUIImGui::End(Initials));
    ImGui::Dummy(ImVec2(Pixels, Pixels));
}

bool FUI::Card(FStringView Id, FStringView Title, FStringView Description, bool bSelected, float Width)
{
    const FUIColors& Colors = GetStyle().Colors;
    const ImVec2 Padding(Scaled(10.0f), Scaled(8.0f));
    const float CardWidth = Width > 0.0f ? Width : ImGui::GetContentRegionAvail().x;
    const float TextWidth = CardWidth - Padding.x * 2.0f;

    float TitleHeight = 0.0f;
    {
        const FUIFontScope Scope(EUIFont::Strong);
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
        const FUIFontScope Scope(EUIFont::Strong);
        DrawList->AddText(ImVec2(Min.x + Padding.x, Min.y + Padding.y), FUIImGui::ToU32(Colors.Text), FUIImGui::Begin(Title), FUIImGui::End(Title));
    }
    DrawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(Min.x + Padding.x, Min.y + Padding.y + TitleHeight + Scaled(3.0f)), FUIImGui::ToU32(Colors.TextMuted),
        FUIImGui::Begin(Description), FUIImGui::End(Description), TextWidth);
    return bClicked;
}

// Buttons

bool FUI::Button(FStringView Label, EUIButton Kind, EUIIcon Icon)
{
    const FString Text = Icon == EUIIcon::None ? FString(Label) : FString::Format("{}  {}", IconText(Icon), Label);
    return StyledButton(Text, Kind, FVector2::Zero());
}

bool FUI::WideButton(FStringView Label, EUIButton Kind, EUIIcon Icon)
{
    const FString Text = Icon == EUIIcon::None ? FString(Label) : FString::Format("{}  {}", IconText(Icon), Label);
    return StyledButton(Text, Kind, FVector2{-FLT_MIN, 0.0f});
}

bool FUI::IconButton(EUIIcon Icon, FStringView Tooltip, EUIButton Kind)
{
    const float Size = ImGui::GetFrameHeight();
    const bool bPressed = StyledButton(FString::Format("{}##{}", IconText(Icon), Tooltip), Kind, FVector2{Size, Size});
    FUI::Tooltip(Tooltip);
    return bPressed;
}

bool FUI::NavItem(EUIIcon Icon, FStringView Label, bool bSelected)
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

bool FUI::StyledButton(FStringView Label, EUIButton Kind, FVector2 Size)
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
    case EUIButton::Danger:
        Fill = Colors.Error.WithAlpha(40);
        Hovered = Colors.Error.WithAlpha(66);
        Pressed = Colors.Error.WithAlpha(90);
        Border = Colors.Error.WithAlpha(115);
        TextColor = Colors.Error;
        break;
    }

    ImGui::PushStyleColor(ImGuiCol_Button, FUIImGui::ToVec4(Fill));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, FUIImGui::ToVec4(Hovered));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, FUIImGui::ToVec4(Pressed));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Border));
    ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(TextColor));
    const FString Text(Label);
    const bool bPressed = ImGui::Button(Text.GetCStr(), FUIImGui::ToVec2(Size));
    ImGui::PopStyleColor(5);
    return bPressed;
}

// Fields

bool FUI::Checkbox(FStringView Label, bool& bValue)
{
    const FString Text(Label);
    return ImGui::Checkbox(Text.GetCStr(), &bValue);
}

bool FUI::Switch(FStringView Label, bool& bValue)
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

bool FUI::Segmented(FStringView Id, TArrayView<const FStringView> Options, int32& Selected, TArrayView<const FStringView> Tooltips)
{
    const FUIColors& Colors = GetStyle().Colors;
    const ImGuiStyle& Style = ImGui::GetStyle();
    const float Inset = Scaled(1.0f);

    float Width = Inset;
    for (const FStringView Option : Options)
    {
        Width += ImGui::CalcTextSize(FUIImGui::Begin(Option), FUIImGui::End(Option)).x + Style.FramePadding.x * 2.0f + Inset;
    }
    const ImVec2 Min = ImGui::GetCursorScreenPos();
    const float Height = ImGui::GetFrameHeight();
    ImGui::GetWindowDrawList()->AddRectFilled(Min, ImVec2(Min.x + Width, Min.y + Height), FUIImGui::ToU32(Colors.Field), Style.FrameRounding);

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
        const ImVec2 ButtonSize(ImGui::CalcTextSize(Label.GetCStr()).x + Style.FramePadding.x * 2.0f, Height - Inset * 2.0f);
        if (ImGui::Button(Label.GetCStr(), ButtonSize) && !bOn)
        {
            Selected = Index;
            bChanged = true;
        }
        if (Tooltips.IsValidIndex(Index))
        {
            FUI::Tooltip(Tooltips[Index]);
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
    ImGui::Dummy(ImVec2(Width, Height));
    return bChanged;
}

bool FUI::TextField(FStringView Id, FString& Value, FStringView Hint, EUIFont Font)
{
    TStaticArray<char, MaxTextFieldLength + 1> Buffer;
    const int32 Length = FMath::Min(Value.Len(), MaxTextFieldLength);
    std::memcpy(Buffer.GetData(), Value.GetCStr(), static_cast<size_t>(Length));
    Buffer[Length] = '\0';

    const FUIFontScope Scope(Font);
    const FString Label = FString::Format("##{}", Id);
    const FString HintText(Hint);
    const bool bChanged = ImGui::InputTextWithHint(Label.GetCStr(), HintText.GetCStr(), Buffer.GetData(), static_cast<size_t>(Buffer.Num()));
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

EUIFieldEvent FUI::CommandField(FStringView Id, FString& Value, FStringView Hint, bool bFocus, const TFunction<TOptional<FString>(EUIFieldKey)>& OnKey)
{
    TStaticArray<char, MaxTextFieldLength + 1> Buffer;
    const int32 Length = FMath::Min(Value.Len(), MaxTextFieldLength);
    std::memcpy(Buffer.GetData(), Value.GetCStr(), static_cast<size_t>(Length));
    Buffer[Length] = '\0';

    const FUIFontScope Scope(EUIFont::Mono);
    const FString Label = FString::Format("##{}", Id);
    const FString HintText(Hint);
    if (bFocus)
    {
        ImGui::SetKeyboardFocusHere();
    }
    const ImGuiInputTextFlags Flags = ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackHistory;
    const bool bSubmitted = ImGui::InputTextWithHint(Label.GetCStr(), HintText.GetCStr(), Buffer.GetData(), static_cast<size_t>(Buffer.Num()), Flags,
        &FUICommandFieldKeys::HandleKey, const_cast<TFunction<TOptional<FString>(EUIFieldKey)>*>(&OnKey));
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

bool FUI::SearchBox(FStringView Id, FString& Text, FStringView Hint)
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

bool FUI::DragFloat(FStringView Id, float& Value, const FUIDragFloat& Options)
{
    const FString Label = FString::Format("##{}", Id);
    const FString Format = Options.Unit.IsEmpty()
        ? FString::Format("%.{}f", Options.Decimals)
        : FString::Format("%.{}f {}", Options.Decimals, Options.Unit);
    const bool bLimited = Options.Min > -3.0e38f || Options.Max < 3.0e38f;
    return ImGui::DragFloat(Label.GetCStr(), &Value, Options.Speed, Options.Min, Options.Max, Format.GetCStr(), bLimited ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None);
}

void FUI::SetNextWidth(float Width)
{
    ImGui::SetNextItemWidth(Width);
}

// Layout

void FUI::SameLine(float Spacing)
{
    ImGui::SameLine(0.0f, Spacing < 0.0f ? -1.0f : Scaled(Spacing));
}

void FUI::Space(float Height)
{
    ImGui::Dummy(ImVec2(0.0f, Scaled(Height < 0.0f ? GetStyle().Metrics.GroupSpacing : Height)));
}

void FUI::Separator()
{
    ImGui::Separator();
}

void FUI::BeginGroup()
{
    ImGui::BeginGroup();
}

void FUI::EndGroup()
{
    ImGui::EndGroup();
}

FVector2 FUI::GetAvailableSize()
{
    return FUIImGui::FromVec2(ImGui::GetContentRegionAvail());
}

float FUI::Scaled(float Size)
{
    return Size * MUIContext::Get().GetScale();
}

float FUI::MeasureText(FStringView Text)
{
    return ImGui::CalcTextSize(FUIImGui::Begin(Text), FUIImGui::End(Text)).x;
}

float FUI::MeasureText(FStringView Text, EUIFont Font)
{
    const FUIFontScope Scope(Font);
    return MeasureText(Text);
}

float FUI::GetLineHeight(EUIFont Font)
{
    const FUIFontScope Scope(Font);
    return ImGui::GetTextLineHeight();
}

FVector2 FUI::GetWorkPosition()
{
    return FUIImGui::FromVec2(ImGui::GetMainViewport()->WorkPos);
}

FVector2 FUI::GetWorkSize()
{
    return FUIImGui::FromVec2(ImGui::GetMainViewport()->WorkSize);
}

float FUI::GetButtonWidth(FStringView Label, EUIIcon Icon)
{
    const FString Text = Icon == EUIIcon::None ? FString(Label) : FString::Format("{}  {}", IconText(Icon), Label);
    return MeasureText(Text) + ImGui::GetStyle().FramePadding.x * 2.0f;
}

FVector2 FUI::GetItemSpacing()
{
    return FUIImGui::FromVec2(ImGui::GetStyle().ItemSpacing);
}

bool FUI::BeginWindow(FStringView Title, bool* bOpen)
{
    const float Margin = Scaled(12.0f);
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(Viewport->WorkPos.x + Margin, Viewport->WorkPos.y + Margin), ImGuiCond_FirstUseEver);
    const FString Name(Title);
    const bool bVisible = ImGui::Begin(Name.GetCStr(), bOpen, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PushItemWidth(Scaled(160.0f));
    return bVisible;
}

void FUI::EndWindow()
{
    ImGui::PopItemWidth();
    ImGui::End();
}

void FUI::BeginOverlay(FStringView Id, FVector2 Position, FVector2 Size, EUISurface Surface, bool bInteractive)
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(FUIImGui::ToVec2(Position));
    ImGui::SetNextWindowSize(FUIImGui::ToVec2(Size));
    ImGui::SetNextWindowViewport(Viewport->ID);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(FUIDraw::SurfaceColor(GetStyle().Colors, Surface)));
    ImGuiWindowFlags Flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;
    if (Size.Y <= 0.0f)
    {
        Flags |= ImGuiWindowFlags_AlwaysAutoResize;
    }
    if (!bInteractive)
    {
        Flags |= ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing;
    }
    const FString Name(Id);
    ImGui::Begin(Name.GetCStr(), nullptr, Flags);
    ImGui::PopStyleColor();
    ImGui::PushItemWidth(-FLT_MIN);
}

void FUI::EndOverlay()
{
    ImGui::PopItemWidth();
    ImGui::End();
}

void FUI::BeginFullWindow(FStringView Id, EUISurface Surface)
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(Viewport->WorkPos);
    ImGui::SetNextWindowSize(Viewport->WorkSize);
    ImGui::SetNextWindowViewport(Viewport->ID);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(FUIDraw::SurfaceColor(GetStyle().Colors, Surface)));
    const ImGuiWindowFlags Flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
        | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoNavFocus;
    const FString Name(Id);
    ImGui::Begin(Name.GetCStr(), nullptr, Flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    ImGui::PushItemWidth(-FLT_MIN);
}

void FUI::EndFullWindow()
{
    ImGui::PopItemWidth();
    ImGui::End();
}

void FUI::BeginPanel(FStringView Id, FVector2 Size, EUISurface Surface, bool bBorder)
{
    const FUIColors& Colors = GetStyle().Colors;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, FUIImGui::ToVec4(FUIDraw::SurfaceColor(Colors, Surface)));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Colors.LineSoft));
    const ImGuiChildFlags Flags = ImGuiChildFlags_AlwaysUseWindowPadding | (bBorder ? ImGuiChildFlags_Borders : ImGuiChildFlags_None);
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    ImGui::BeginChild("##Panel", FUIImGui::ToVec2(Size), Flags);
    ImGui::PopStyleColor(2);
    ImGui::PushItemWidth(-FLT_MIN);
}

void FUI::EndPanel()
{
    ImGui::PopItemWidth();
    ImGui::EndChild();
    ImGui::PopID();
}

void FUI::PanelHeader(FStringView Title, FStringView Detail)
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

    const FUIFontScope Scope(EUIFont::Strong);
    const float TextTop = Top + (Height - ImGui::GetTextLineHeight()) * 0.5f;
    DrawList->AddText(ImVec2(Min.x + Style.WindowPadding.x + Scaled(2.0f), TextTop), FUIImGui::ToU32(Colors.Text), FUIImGui::Begin(Title), FUIImGui::End(Title));
    if (!Detail.IsEmpty())
    {
        const FUIFontScope DetailScope(EUIFont::Text);
        const float DetailWidth = ImGui::CalcTextSize(FUIImGui::Begin(Detail), FUIImGui::End(Detail)).x;
        DrawList->AddText(ImVec2(Max.x - Style.WindowPadding.x - Scaled(2.0f) - DetailWidth, TextTop), FUIImGui::ToU32(Colors.TextFaint), FUIImGui::Begin(Detail), FUIImGui::End(Detail));
    }

    ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, Max.y + Style.ItemSpacing.y));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
}

// Tables, lists and properties

bool FUI::BeginTable(FStringView Id, TArrayView<const FUIColumn> Columns, float Height, bool bShowHeader)
{
    const ImGuiTableFlags Flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY | ImGuiTableFlags_PadOuterX;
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
        const FUIFontScope Scope(EUIFont::Strong);
        ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(GetStyle().Colors.TextFaint));
        ImGui::TableHeadersRow();
        ImGui::PopStyleColor();
    }
    return true;
}

float FUI::GetTableHeight(int32 Rows, bool bShowHeader)
{
    const ImGuiStyle& ImStyle = ImGui::GetStyle();
    const float Row = FMath::Max(Scaled(GetStyle().Metrics.RowHeight), ImGui::GetFrameHeight() + ImStyle.CellPadding.y * 2.0f);
    const float Header = bShowHeader ? ImGui::GetTextLineHeight() + ImStyle.CellPadding.y * 2.0f : 0.0f;
    return Row * static_cast<float>(FMath::Max(Rows, 1)) + Header + Scaled(4.0f);
}

void FUI::TableRow()
{
    ImGui::TableNextRow(ImGuiTableRowFlags_None, Scaled(GetStyle().Metrics.RowHeight));
}

void FUI::TableColumn()
{
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
}

bool FUI::SelectableRow(FStringView Id, bool bSelected, float Height)
{
    const ImVec2 Start = ImGui::GetCursorPos();
    const float RowHeight = Scaled(Height > 0.0f ? Height : GetStyle().Metrics.RowHeight) - ImGui::GetStyle().CellPadding.y * 2.0f;
    const FString Label = FString::Format("##{}", Id);
    const ImGuiSelectableFlags Flags = ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap | ImGuiSelectableFlags_AllowDoubleClick;
    const bool bClicked = ImGui::Selectable(Label.GetCStr(), bSelected, Flags, ImVec2(0.0f, RowHeight));
    ImGui::SetCursorPos(Start);
    ImGui::AlignTextToFramePadding();
    return bClicked;
}

void FUI::EndTable()
{
    ImGui::EndTable();
}

bool FUI::WasDoubleClicked()
{
    return ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
}

bool FUI::BeginProperties(FStringView Id)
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

void FUI::Property(FStringView Label)
{
    TableRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    Text(Label, EUITone::Muted);
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::SetNextItemWidth(-FLT_MIN);
}

void FUI::EndProperties()
{
    ImGui::EndTable();
}

void FUI::BeginLog(FStringView Id, FVector2 Size)
{
    const FUIColors& Colors = GetStyle().Colors;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, FUIImGui::ToVec4(Colors.Field));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Colors.LineSoft));
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    ImGui::BeginChild("##Log", FUIImGui::ToVec2(Size), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    ImGui::PopStyleColor(2);
    PushFont(EUIFont::Mono);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
}

void FUI::LogLine(FStringView Text, EUITone Tone)
{
    const FUIColors& Colors = GetStyle().Colors;
    const float LineHeight = ImGui::GetTextLineHeight() + Scaled(2.0f);
    const int32 Index = static_cast<int32>(ImGui::GetCursorPosY() / LineHeight);
    const ImVec2 Min = ImGui::GetCursorScreenPos();
    const ImVec2 Max(Min.x + FMath::Max(ImGui::GetContentRegionAvail().x, ImGui::GetWindowWidth()), Min.y + LineHeight);
    if (Index % 2 == 1)
    {
        ImGui::GetWindowDrawList()->AddRectFilled(Min, Max, FUIImGui::ToU32(Colors.Panel));
    }
    ImGui::SetCursorScreenPos(ImVec2(Min.x + Scaled(6.0f), Min.y + Scaled(1.0f)));
    FUIDraw::ColoredText(Text, Tone == EUITone::Normal ? Colors.TextCode : GetStyle().GetToneColor(Tone));
    ImGui::SetCursorScreenPos(ImVec2(Min.x, Max.y));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
}

void FUI::EndLog(bool bFollow)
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

bool FUI::BeginTabs(FStringView Id)
{
    const FString Name(Id);
    return ImGui::BeginTabBar(Name.GetCStr());
}

bool FUI::BeginTab(FStringView Label)
{
    const FString Name(Label);
    return ImGui::BeginTabItem(Name.GetCStr());
}

void FUI::EndTab()
{
    ImGui::EndTabItem();
}

void FUI::EndTabs()
{
    ImGui::EndTabBar();
}

// Menus

bool FUI::BeginMainMenuBar()
{
    return ImGui::BeginMainMenuBar();
}

void FUI::EndMainMenuBar()
{
    ImGui::EndMainMenuBar();
}

bool FUI::BeginMenu(FStringView Label, bool bEnabled)
{
    const FString Text(Label);
    return ImGui::BeginMenu(Text.GetCStr(), bEnabled);
}

void FUI::EndMenu()
{
    ImGui::EndMenu();
}

bool FUI::MenuItem(FStringView Label, FStringView Shortcut, bool bChecked, bool bEnabled)
{
    const FString Text(Label);
    const FString ShortcutText(Shortcut);
    return ImGui::MenuItem(Text.GetCStr(), Shortcut.IsEmpty() ? nullptr : ShortcutText.GetCStr(), bChecked, bEnabled);
}

void FUI::PanelMenuItems()
{
    MUIContext& Context = MUIContext::Get();
    FUIPanelRegistry& Panels = Context.GetPanels();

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
        if (Groups.Num() > 1)
        {
            const FUIFontScope Scope(EUIFont::Section);
            ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(GetStyle().Colors.TextFaint));
            const FString Label = Group.ToUpper();
            ImGui::SeparatorText(Label.GetCStr());
            ImGui::PopStyleColor();
        }
        for (const FUIPanel& Panel : Panels.GetPanels())
        {
            if (Panel.Desc.Group != Group)
            {
                continue;
            }
            const FString Label = Panel.Desc.Icon == EUIIcon::None
                ? FString::Format("{}###{}", Panel.Desc.Title, Panel.Desc.Id)
                : FString::Format("{}  {}###{}", IconText(Panel.Desc.Icon), Panel.Desc.Title, Panel.Desc.Id);
            if (ImGui::MenuItem(Label.GetCStr(), nullptr, Panel.bOpen))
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

void FUI::LayoutMenuItems()
{
    MUIContext& Context = MUIContext::Get();
    {
        const FUIFontScope Scope(EUIFont::Section);
        ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(GetStyle().Colors.TextFaint));
        ImGui::SeparatorText("LAYOUTS");
        ImGui::PopStyleColor();
    }
    for (const FString& Name : Context.GetLayoutNames())
    {
        const bool bCurrent = Name == Context.GetLayoutName();
        const FString Label = FString::Format("{}###Layout.{}", Name, Name);
        const char* const Source = MUIContext::IsPresetLayout(Name) ? "engine" : "yours";
        if (ImGui::MenuItem(Label.GetCStr(), Source, bCurrent))
        {
            Context.ApplyLayout(Name);
        }
    }
    Separator();
    if (MenuItem("Save layout as\xE2\x80\xA6"))
    {
        Context.OpenSaveLayoutDialog();
    }
    if (MenuItem("Reset to Default"))
    {
        Context.ResetLayout();
        Context.Notify(EUINotify::Info, "Layout reset to Default.");
    }
}

void FUI::LayoutStatus()
{
    const MUIContext& Context = MUIContext::Get();
    const FString Name = Context.GetLayoutName();
    const FStringView Modified = "\xC2\xB7 modified";
    float Width = MeasureText("Layout:") + Scaled(4.0f) + MeasureText(Name) + ImGui::GetStyle().ItemSpacing.x;
    if (Context.IsLayoutModified())
    {
        Width += Scaled(4.0f) + MeasureText(Modified);
    }
    const float Right = ImGui::GetWindowContentRegionMax().x;
    if (ImGui::GetCursorPosX() < Right - Width)
    {
        ImGui::SetCursorPosX(Right - Width);
    }
    Text("Layout:", EUITone::Faint);
    SameLine(Scaled(4.0f));
    Text(Name, EUITone::Muted);
    if (Context.IsLayoutModified())
    {
        SameLine(Scaled(4.0f));
        Text(Modified, EUITone::Faint);
    }
}

// Feedback

void FUI::Tooltip(FStringView Text)
{
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
    {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(Scaled(320.0f));
        ImGui::TextUnformatted(FUIImGui::Begin(Text), FUIImGui::End(Text));
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

void FUI::ProgressBar(float Fraction, FStringView Overlay)
{
    const FString Text(Overlay);
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, FUIImGui::ToVec4(GetStyle().Colors.Accent));
    ImGui::ProgressBar(FMath::Clamp(Fraction, 0.0f, 1.0f), ImVec2(-FLT_MIN, 0.0f), Overlay.IsEmpty() ? nullptr : Text.GetCStr());
    ImGui::PopStyleColor();
}

void FUI::CommandLine(FStringView Command)
{
    Text("Same as running", EUITone::Faint);

    TStaticArray<char, MaxTextFieldLength + 1> Buffer;
    const int32 Length = FMath::Min(Command.Len(), MaxTextFieldLength);
    std::memcpy(Buffer.GetData(), Command.GetData(), static_cast<size_t>(Length));
    Buffer[Length] = '\0';

    ImGui::PushID(FUIImGui::Begin(Command), FUIImGui::End(Command));
    const float CopyWidth = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x;
    {
        const FUIFontScope Scope(EUIFont::Mono);
        ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(GetStyle().Colors.Prefab));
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

void FUI::Notify(EUINotify Kind, FStringView Text)
{
    MUIContext::Get().Notify(Kind, Text);
}

void FUI::OpenConfirm(FStringView Id)
{
    const FString Name(Id);
    ImGui::OpenPopup(Name.GetCStr());
}

EUIConfirm FUI::ConfirmDialog(FStringView Id, FStringView Title, FStringView Text, FStringView ConfirmLabel, EUIButton ConfirmKind)
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(Viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Scaled(16.0f), Scaled(14.0f)));

    EUIConfirm Result = EUIConfirm::Waiting;
    const FString Name(Id);
    const ImGuiWindowFlags Flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;
    if (ImGui::BeginPopupModal(Name.GetCStr(), nullptr, Flags))
    {
        FUI::Title(Title);
        Space(6.0f);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + Scaled(360.0f));
        FUIDraw::ColoredText(Text, GetStyle().Colors.TextMuted);
        ImGui::PopTextWrapPos();
        Space(14.0f);

        const float ButtonsWidth = MeasureText("Cancel") + MeasureText(ConfirmLabel) + ImGui::GetStyle().FramePadding.x * 4.0f + ImGui::GetStyle().ItemSpacing.x;
        ImGui::SetCursorPosX(FMath::Max(ImGui::GetCursorPosX(), ImGui::GetCursorPosX() + Scaled(360.0f) - ButtonsWidth));
        if (Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape))
        {
            Result = EUIConfirm::Cancelled;
            ImGui::CloseCurrentPopup();
        }
        SameLine();
        if (Button(ConfirmLabel, ConfirmKind))
        {
            Result = EUIConfirm::Confirmed;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    return Result;
}

FString FUI::IconText(EUIIcon Icon)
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

const FUIStyle& FUI::GetStyle()
{
    return MUIContext::Get().GetStyle();
}

void FUI::BeginDisabled(bool bDisabled)
{
    ImGui::BeginDisabled(bDisabled);
}

void FUI::EndDisabled()
{
    ImGui::EndDisabled();
}

void FUI::PushFont(EUIFont Font)
{
    const MUIContext& Context = MUIContext::Get();
    ImGui::PushFont(Context.GetFont(Font), Context.GetFontSize(Font));
}

void FUI::PopFont()
{
    ImGui::PopFont();
}

FUIFontScope::FUIFontScope(EUIFont Font)
{
    FUI::PushFont(Font);
}

FUIFontScope::~FUIFontScope()
{
    FUI::PopFont();
}

FUIDisabledScope::FUIDisabledScope(bool bDisabled)
{
    FUI::BeginDisabled(bDisabled);
}

FUIDisabledScope::~FUIDisabledScope()
{
    FUI::EndDisabled();
}
