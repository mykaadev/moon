#include "UI/Libraries/LUILibrary.h"

#include "UI/Libraries/LUIDrawLibrary.h"
#include "UI/Libraries/LUIGlyphsLibrary.h"
#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Types/FUIRecordScope.h"

#include <bit>
#include <imgui_internal.h>

// The numbers from and below which a field shows three digits instead of its decimals
static constexpr float SmallestShown = 0.0001f;
static constexpr float SmallBelow = 0.1f;

bool LUILibrary::ToggleChip(FStringView Id, FStringView Label, FColor Color, bool bOn)
{
    // A rounded box on the line of the widgets beside it, the label in the middle
    const ImVec2 TextSize = ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Label), LUIImGuiLibrary::End(Label));
    const ImVec2 Padding(Scaled(9.0f), Scaled(2.0f));
    const float Height = LMathLibrary::Min(ImGui::GetFrameHeight(), TextSize.y + Padding.y * 2.0f + Scaled(4.0f));
    const ImVec2 Size(TextSize.x + Padding.x * 2.0f, Height);
    const ImVec2 Min(ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y + LMathLibrary::Max(0.0f, (ImGui::GetFrameHeight() - Size.y) * 0.5f));
    const ImVec2 Max(Min.x + Size.x, Min.y + Size.y);
    const FString ButtonId = FString::Format("##Chip.{}", Id);
    const bool bClicked = ImGui::InvisibleButton(ButtonId.GetCStr(), ImVec2(Size.x, LMathLibrary::Max(Size.y, ImGui::GetFrameHeight())));
    const bool bHovered = ImGui::IsItemHovered();

    // Off: the color's border and text; on: filled with the color, dark text
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    const float Rounding = Size.y * 0.5f;
    if (bOn)
    {
        DrawList->AddRectFilled(Min, Max, LUIImGuiLibrary::ToU32(bHovered ? Color.WithAlpha(230) : Color), Rounding);
    }
    else
    {
        if (bHovered)
        {
            DrawList->AddRectFilled(Min, Max, LUIImGuiLibrary::ToU32(Color.WithAlpha(40)), Rounding);
        }
        DrawList->AddRect(Min, Max, LUIImGuiLibrary::ToU32(Color.WithAlpha(bHovered ? 255 : 170)), Rounding, 0, 1.0f);
    }
    const FColor TextColor = bOn ? GetStyle().Colors.Base : Color;
    DrawList->AddText(ImVec2(Min.x + Padding.x, Min.y + (Size.y - TextSize.y) * 0.5f), LUIImGuiLibrary::ToU32(TextColor), LUIImGuiLibrary::Begin(Label), LUIImGuiLibrary::End(Label));
    return bClicked;
}

bool LUILibrary::Card(FStringView Id, FStringView Title, FStringView Description, bool bSelected, float Width)
{
    const FUIColors& Colors = GetStyle().Colors;
    const ImVec2 Padding(Scaled(10.0f), Scaled(8.0f));
    const float CardWidth = Width > 0.0f ? Width : ImGui::GetContentRegionAvail().x;
    const float TextWidth = CardWidth - Padding.x * 2.0f;

    float TitleHeight = 0.0f;
    {
        const MUIFontScope Scope(EUIFont::Strong);
        TitleHeight = ImGui::GetTextLineHeight();
    }
    const float DescriptionHeight = ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Description), LUIImGuiLibrary::End(Description), false, TextWidth).y;
    const ImVec2 Size(CardWidth, Padding.y * 2.0f + TitleHeight + Scaled(3.0f) + DescriptionHeight);

    const ImVec2 Min = ImGui::GetCursorScreenPos();
    ImGui::PushID(LUIImGuiLibrary::Begin(Id), LUIImGuiLibrary::End(Id));
    const bool bClicked = ImGui::InvisibleButton("##Card", Size);
    ImGui::PopID();
    const bool bHovered = ImGui::IsItemHovered();

    const ImVec2 Max(Min.x + Size.x, Min.y + Size.y);
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    const float Rounding = Scaled(5.0f);
    DrawList->AddRectFilled(Min, Max, LUIImGuiLibrary::ToU32(bSelected ? Colors.Accent.WithAlpha(26) : (bHovered ? Colors.Raised : Colors.Panel)), Rounding);
    DrawList->AddRect(Min, Max, LUIImGuiLibrary::ToU32(bSelected ? Colors.Accent : Colors.Line), Rounding, ImDrawFlags_None, bSelected ? Scaled(1.5f) : 1.0f);
    {
        const MUIFontScope Scope(EUIFont::Strong);
        DrawList->AddText(ImVec2(Min.x + Padding.x, Min.y + Padding.y), LUIImGuiLibrary::ToU32(Colors.Text), LUIImGuiLibrary::Begin(Title), LUIImGuiLibrary::End(Title));
    }
    DrawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(Min.x + Padding.x, Min.y + Padding.y + TitleHeight + Scaled(3.0f)), LUIImGuiLibrary::ToU32(Colors.TextMuted),
        LUIImGuiLibrary::Begin(Description), LUIImGuiLibrary::End(Description), TextWidth);
    return bClicked;
}

bool LUILibrary::Button(FStringView Label, EUIButton Type, FUIIcon Icon, FUISite Site)
{
    const FUIRecordScope Record("Button", Label, "Control, ControlLine, Text, FramePadding, Rounding", Site);
    const FString Text = IconLabel(Icon, Label);
    return LUIDrawLibrary::StyledButton(Text, Type, FVector2::Zero());
}

bool LUILibrary::ToolButton(FStringView Label, FUIIcon Icon, EUITone Tone, float MinWidth, FUISite Site)
{
    const FUIRecordScope Record("ToolButton", Label, "TextCode, Hover, ControlActive, FramePadding, Rounding", Site);
    const FString Text = Label.IsEmpty() ? IconText(Icon) : IconLabel(Icon, Label);
    const FUIColors& Colors = GetStyle().Colors;
    const FColor TextColor = Tone == EUITone::Normal ? Colors.TextCode : LUIStylesLibrary::GetToneColor(GetStyle(), Tone);
    ImGui::PushStyleColor(ImGuiCol_Button, LUIImGuiLibrary::ToVec4(FColor::Transparent()));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, LUIImGuiLibrary::ToVec4(Colors.Hover));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, LUIImGuiLibrary::ToVec4(Colors.ControlActive));
    ImGui::PushStyleColor(ImGuiCol_Border, LUIImGuiLibrary::ToVec4(FColor::Transparent()));
    ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(TextColor));
    const MUIFontScope Scope(Label.IsEmpty() ? EUIFont::Text : EUIFont::Strong);
    const float Width = LMathLibrary::Max(MinWidth, ImGui::CalcTextSize(Text.GetCStr(), nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.0f);
    const bool bPressed = ImGui::Button(Text.GetCStr(), ImVec2(Width, 0.0f));
    ImGui::PopStyleColor(5);
    return bPressed;
}

bool LUILibrary::WideButton(FStringView Label, EUIButton Type, FUIIcon Icon, float Reserve, FUISite Site)
{
    const FUIRecordScope Record("Button", Label, "Control, ControlLine, Text, FramePadding, Rounding", Site);
    const FString Text = IconLabel(Icon, Label);
    return LUIDrawLibrary::StyledButton(Text, Type, FVector2(Reserve > 0.0f ? ImGui::GetContentRegionAvail().x - Reserve : LUIImGuiLibrary::FillWidth, 0.0f));
}

bool LUILibrary::IconButton(FUIIcon Icon, FStringView Tooltip, EUIButton Type, FUISite Site)
{
    const FUIRecordScope Record("IconButton", Tooltip, "TextMuted, Hover, FramePadding, Rounding", Site);
    return DrawIconButton(Icon, Tooltip, Type, LUIStylesLibrary::GetButtonColors(GetStyle(), Type).Text);
}

bool LUILibrary::IconButton(FUIIcon Icon, FStringView Tooltip, FColor IconColor, FUISite Site)
{
    const FUIRecordScope Record("IconButton", Tooltip, "TextMuted, Hover, FramePadding, Rounding", Site);
    return DrawIconButton(Icon, Tooltip, EUIButton::Ghost, IconColor);
}

bool LUILibrary::DrawIconButton(FUIIcon Icon, FStringView Tooltip, EUIButton Type, FColor IconColor)
{
    // The icon's own shape sits in the middle of the square, whatever room the font leaves around it
    const float Size = ImGui::GetFrameHeight();
    const bool bPressed = LUIDrawLibrary::StyledButton(FString::Format("##{}", Tooltip), Type, FVector2(Size, Size));
    const ImVec2 Min = ImGui::GetItemRectMin();
    const ImVec2 Max = ImGui::GetItemRectMax();
    LUIGlyphsLibrary::DrawCentered(*ImGui::GetWindowDrawList(), ImVec2((Min.x + Max.x) * 0.5f, (Min.y + Max.y) * 0.5f), IconText(Icon), ImGui::GetColorU32(LUIImGuiLibrary::ToVec4(IconColor)));
    LUILibrary::Tooltip(Tooltip);
    return bPressed;
}

bool LUILibrary::NavItem(FUIIcon Icon, FStringView Label, bool bSelected)
{
    const FUIColors& Colors = GetStyle().Colors;
    ImGui::PushStyleColor(ImGuiCol_Header, LUIImGuiLibrary::ToVec4(Colors.Accent.WithAlpha(41)));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, LUIImGuiLibrary::ToVec4(Colors.Hover));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, LUIImGuiLibrary::ToVec4(Colors.Accent.WithAlpha(60)));
    ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(bSelected ? Colors.Text : Colors.TextMuted));
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));
    const FString Text = FString::Format("{}   {}", IconText(Icon), Label);
    const bool bPressed = ImGui::Selectable(Text.GetCStr(), bSelected, ImGuiSelectableFlags_None, ImVec2(0.0f, Scaled(GetStyle().Metrics.RowHeight + 4.0f)));
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(4);
    return bPressed;
}

bool LUILibrary::Checkbox(FStringView Label, bool& bValue, FUISite Site)
{
    const FUIRecordScope Record("Checkbox", Label, "Field, Line, Accent, Text, FramePadding", Site);
    const FString Text(Label);
    return ImGui::Checkbox(Text.GetCStr(), &bValue);
}

MUIMixedScope::MUIMixedScope(bool bMixed)
{
    ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, bMixed);
}

MUIMixedScope::~MUIMixedScope()
{
    ImGui::PopItemFlag();
}

bool LUILibrary::Switch(FStringView Label, bool& bValue, FUISite Site)
{
    const FUIRecordScope Record("Switch", Label, "Accent, ControlLine, TextFaint, OnAccent, Text", Site);
    const FUIColors& Colors = GetStyle().Colors;
    const ImVec2 TrackSize(Scaled(28.0f), Scaled(16.0f));
    const ImVec2 Min = ImGui::GetCursorScreenPos();
    const float Top = Min.y + (ImGui::GetFrameHeight() - TrackSize.y) * 0.5f;

    ImGui::PushID(LUIImGuiLibrary::Begin(Label), LUIImGuiLibrary::End(Label));
    const bool bPressed = ImGui::InvisibleButton("##Switch", ImVec2(TrackSize.x, ImGui::GetFrameHeight()));
    ImGui::PopID();
    if (bPressed)
    {
        bValue = !bValue;
    }

    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    const FColor Track = bValue ? Colors.Accent : (ImGui::IsItemHovered() ? Colors.TextFaint : Colors.ControlLine);
    DrawList->AddRectFilled(ImVec2(Min.x, Top), ImVec2(Min.x + TrackSize.x, Top + TrackSize.y), LUIImGuiLibrary::ToU32(Track), TrackSize.y * 0.5f);
    const float KnobRadius = TrackSize.y * 0.5f - Scaled(2.0f);
    const float KnobX = bValue ? Min.x + TrackSize.x - TrackSize.y * 0.5f : Min.x + TrackSize.y * 0.5f;
    DrawList->AddCircleFilled(ImVec2(KnobX, Top + TrackSize.y * 0.5f), KnobRadius, LUIImGuiLibrary::ToU32(bValue ? Colors.OnAccent : Colors.Text));

    // What follows ## is the id alone
    const int32 IdStart = Label.Find("##");
    const FStringView Shown = IdStart != IndexNone ? Label.Left(IdStart) : Label;
    if (!Shown.IsEmpty())
    {
        ImGui::SameLine(0.0f, Scaled(8.0f));
        ImGui::AlignTextToFramePadding();
        Text(Shown);
    }
    return bPressed;
}

float LUILibrary::GetSegmentedWidth(TArrayView<const FStringView> Options)
{
    const float Inset = Scaled(1.0f);
    float Width = Inset;
    for (const FStringView Option : Options)
    {
        Width += ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Option), LUIImGuiLibrary::End(Option)).x + ImGui::GetStyle().FramePadding.x * 2.0f + Inset;
    }
    return Width;
}

bool LUILibrary::Segmented(FStringView Id, TArrayView<const FStringView> Options, int32& Selected, TArrayView<const FStringView> Tooltips, float Width, FUISite Site)
{
    const FUIRecordScope Record("Segmented", Id, "Field, ControlActive, Text, TextMuted, FramePadding, Rounding", Site);
    const FUIColors& Colors = GetStyle().Colors;
    const ImGuiStyle& Style = ImGui::GetStyle();
    const float Inset = Scaled(1.0f);

    // With a width, the options share it equally; without, each fits its label
    const float FitWidth = GetSegmentedWidth(Options);
    const float TotalWidth = Width > 0.0f ? Width : FitWidth;
    const float SharedWidth = (TotalWidth - Inset * static_cast<float>(Options.Num() + 1)) / static_cast<float>(LMathLibrary::Max(Options.Num(), 1));
    const ImVec2 Min = ImGui::GetCursorScreenPos();
    const float Height = ImGui::GetFrameHeight();
    ImGui::GetWindowDrawList()->AddRectFilled(Min, ImVec2(Min.x + TotalWidth, Min.y + Height), LUIImGuiLibrary::ToU32(Colors.Field), Style.FrameRounding);

    bool bChanged = false;
    ImGui::PushID(LUIImGuiLibrary::Begin(Id), LUIImGuiLibrary::End(Id));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Inset, 0.0f));
    ImGui::SetCursorScreenPos(ImVec2(Min.x + Inset, Min.y + Inset));
    for (int32 Index = 0; Index < Options.Num(); ++Index)
    {
        const bool bOn = Index == Selected;
        ImGui::PushStyleColor(ImGuiCol_Button, LUIImGuiLibrary::ToVec4(bOn ? Colors.ControlActive : FColor::Transparent()));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, LUIImGuiLibrary::ToVec4(bOn ? Colors.ControlActive : Colors.Hover));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, LUIImGuiLibrary::ToVec4(Colors.ControlActive));
        ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(bOn ? Colors.Text : Colors.TextMuted));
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
            LUILibrary::Tooltip(Tooltips[Index]);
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

bool LUILibrary::TextField(FStringView Id, FString& Value, FStringView Hint, EUIFont Font, EUITone Tone, FUISite Site)
{
    const FUIRecordScope Record("TextField", Id, "Field, Line, Text, FramePadding, Rounding, TextSize", Site);
    const MUIFontScope Scope(Font);
    // An error also colors the border, so the field that needs fixing stands out
    ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(Tone == EUITone::Normal ? GetStyle().Colors.Text : LUIStylesLibrary::GetToneColor(GetStyle(), Tone)));
    ImGui::PushStyleColor(ImGuiCol_Border, LUIImGuiLibrary::ToVec4(Tone == EUITone::Error ? GetStyle().Colors.Error.WithAlpha(180) : GetStyle().Colors.Line));
    const bool bChanged = LUIImGuiLibrary::TextField(FString::Format("##{}", Id), Hint, Value);
    ImGui::PopStyleColor(2);
    return bChanged;
}

bool LUILibrary::TextArea(FStringView Id, FString& Value, const FUITextArea& Options, FUISite Site)
{
    const FUIRecordScope Record("TextArea", Id, "Field, Line, Text, FramePadding, Rounding, TextSize", Site);
    const FString Label = FString::Format("##{}", Id);
    const ImGuiID Field = ImGui::GetID(Label.GetCStr());
    ImGuiInputTextState* const State = ImGui::GetInputTextState(Field);
    const bool bSame = State != nullptr && FStringView(State->GetText(), State->TextLen) == Value;
    if (!bSame && ImGui::GetActiveID() == Field)
    {
        // The owner changed the text while the field has the keyboard, as its undo does
        State->ReloadUserBufAndMoveToEnd();
    }

    // The cursor stays known after a click elsewhere, such as on what goes in. It is set once the field has the keyboard
    ImGuiStorage& Storage = *ImGui::GetStateStorage();
    const bool bInsert = !Options.Insert.IsEmpty();
    if (bInsert)
    {
        const int32 Cursor = bSame ? State->GetCursorPos() : Value.Len();
        const bool bSelected = bSame && State->HasSelection();
        const int32 Start = bSelected ? LMathLibrary::Min(State->GetSelectionStart(), State->GetSelectionEnd()) : Cursor;
        const int32 End = bSelected ? LMathLibrary::Max(State->GetSelectionStart(), State->GetSelectionEnd()) : Cursor;
        Value = FString::Format("{}{}{}", Value.Left(Start), Options.Insert, Value.Mid(End));
        Storage.SetInt(Field, Start + Options.Insert.Len() + 1);
    }
    else if (Options.bFocus)
    {
        Storage.SetInt(Field, Value.Len() + 1);
    }
    if (bInsert || Options.bFocus)
    {
        ImGui::SetKeyboardFocusHere();
    }

    // As tall as its lines, which wrap where the field wraps them
    const ImGuiStyle& ImStyle = ImGui::GetStyle();
    const float Width = ImGui::CalcItemWidth();
    const int32 Lines = LUIImGuiLibrary::CountLines(Value, Width - ImStyle.FramePadding.x * 2.0f - ImStyle.ScrollbarSize);
    const float Height = ImGui::GetFontSize() * static_cast<float>(LMathLibrary::Clamp(Lines, Options.MinLines, Options.MaxLines)) + ImStyle.FramePadding.y * 2.0f;
    const FUIColors& Colors = GetStyle().Colors;
    ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(Colors.Text));
    ImGui::PushStyleColor(ImGuiCol_Border, LUIImGuiLibrary::ToVec4(Colors.Line));
    const bool bChanged = LUIImGuiLibrary::TextArea(Label, Options.Hint, Value, ImVec2(Width, Height), Options.bUndo ? ImGuiInputTextFlags_None : ImGuiInputTextFlags_NoUndoRedo);
    ImGui::PopStyleColor(2);
    if (ImGui::IsItemActive())
    {
        HoldShortcut("Esc");
        if (const int32 Cursor = Storage.GetInt(Field); Cursor > 0)
        {
            ImGui::GetInputTextState(Field)->SetSelection(Cursor - 1, Cursor - 1);
            Storage.SetInt(Field, 0);
        }
    }
    return bChanged || bInsert;
}

EUIFieldEvent LUILibrary::ValueField(FStringView Id, FString& Value, const FUIValueField& Options, FUISite Site)
{
    const FUIRecordScope Record("ValueField", Id, "Field, Line, Text, FramePadding, Rounding, TextSize", Site);
    const FString Label = FString::Format("##{}", Id);
    const auto FindProblem = [&Value, &Options](FStringView Typed)
    {
        const TResult<void> Checked = Options.Check && Typed != Value ? Options.Check(Typed) : TResult<void>();
        return Checked.IsError() ? Checked.GetError().Message : FString();
    };

    // Enter waits while the text cannot be the value
    const ImGuiID Field = ImGui::GetID(Label.GetCStr());
    const ImGuiInputTextState* const State = ImGui::GetActiveID() == Field ? ImGui::GetInputTextState(Field) : nullptr;
    const FString Problem = State != nullptr ? FindProblem(FStringView(State->TextSrc, State->TextLen)) : FString();
    if (!Problem.IsEmpty())
    {
        const ImGuiID Nobody = ImGui::GetID("##EnterWaits");
        ImGui::SetKeyOwner(ImGuiKey_Enter, Nobody);
        ImGui::SetKeyOwner(ImGuiKey_KeypadEnter, Nobody);
    }

    const FUIColors& Colors = GetStyle().Colors;
    const MUIFontScope Scope(Options.Font);
    if (Options.bFocus)
    {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(Problem.IsEmpty() ? Colors.Text : Colors.Error));
    ImGui::PushStyleColor(ImGuiCol_Border, LUIImGuiLibrary::ToVec4(Problem.IsEmpty() ? Colors.Line : Colors.Error.WithAlpha(180)));
    ImGui::PushItemFlag(ImGuiItemFlags_LiveEditOnInputText, false);
    FString Edited = Value;
    LUIImGuiLibrary::TextField(Label, Options.Hint, Edited, ImGuiInputTextFlags_AutoSelectAll);
    ImGui::PopItemFlag();
    ImGui::PopStyleColor(2);
    if (ImGui::IsItemActive())
    {
        HoldShortcut("Esc");
    }
    if (!ImGui::IsItemDeactivated())
    {
        DrawFieldProblem(Problem);
        return EUIFieldEvent::None;
    }

    // Left: a text that cannot be the value goes, as with Escape
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || !FindProblem(Edited).IsEmpty())
    {
        return EUIFieldEvent::Cancelled;
    }
    Value = MoveTemp(Edited);
    return EUIFieldEvent::Submitted;
}

void LUILibrary::DrawFieldProblem(FStringView Problem)
{
    if (Problem.IsEmpty())
    {
        return;
    }

    // Right under the field, over everything else
    const ImVec2 Place(ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y + Scaled(2.0f));
    ImGui::SetNextWindowPos(Place);
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(Scaled(320.0f));
    Text(Problem, EUITone::Error);
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
}

bool LUILibrary::WasEntered()
{
    return ImGui::IsItemDeactivated()
        && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false));
}

EUIFieldEvent LUILibrary::CommandField(FStringView Id, FString& Value, FStringView Hint, bool bFocus,
    const TFunction<TOptional<FString>(EUIFieldKey)>& OnKey, EUIFont Font)
{
    const MUIFontScope Scope(Font);
    const FString Label = FString::Format("##{}", Id);

    // Kept until the field has the keyboard: the cursor must go to the end
    int* const ToEnd = ImGui::GetStateStorage()->GetIntRef(ImGui::GetID(Label.GetCStr()), 0);
    if (bFocus)
    {
        ImGui::SetKeyboardFocusHere();
        *ToEnd = 1;
    }
    const ImGuiInputTextFlags Flags = ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackCompletion
        | ImGuiInputTextFlags_CallbackHistory | ImGuiInputTextFlags_CallbackAlways;

    // Hands Tab, Up and Down to the owner, and replaces the text when the owner returns some
    const auto HandleKey = [&OnKey, ToEnd](ImGuiInputTextCallbackData& Data)
    {
        if (Data.EventFlag == ImGuiInputTextFlags_CallbackAlways)
        {
            if (*ToEnd != 0)
            {
                *ToEnd = 0;
                Data.CursorPos = Data.BufTextLen;
                Data.ClearSelection();
            }
            return;
        }
        EUIFieldKey Key = EUIFieldKey::Tab;
        if (Data.EventFlag == ImGuiInputTextFlags_CallbackHistory)
        {
            Key = Data.EventKey == ImGuiKey_UpArrow ? EUIFieldKey::Up : EUIFieldKey::Down;
        }
        if (const TOptional<FString> Text = OnKey(Key))
        {
            Data.DeleteChars(0, Data.BufTextLen);
            Data.InsertChars(0, Text->GetCStr());
        }
    };

    // A command line has no frame: it sits on the surface it types into
    ImGui::PushStyleColor(ImGuiCol_FrameBg, LUIImGuiLibrary::ToVec4(FColor::Transparent()));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, LUIImGuiLibrary::ToVec4(FColor::Transparent()));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, LUIImGuiLibrary::ToVec4(FColor::Transparent()));
    ImGui::PushStyleColor(ImGuiCol_NavCursor, LUIImGuiLibrary::ToVec4(FColor::Transparent()));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    const bool bSubmitted = LUIImGuiLibrary::TextField(Label, Hint, Value, Flags, HandleKey);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(4);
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

bool LUILibrary::SearchBox(FStringView Id, FString& Text, FStringView Hint, FUISite Site)
{
    const FUIRecordScope Record("SearchBox", Id, "Field, Line, TextFaint, FramePadding, Rounding", Site);
    const bool bHasText = !Text.IsEmpty();
    const float ClearWidth = bHasText ? ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x : 0.0f;
    ImGui::SetNextItemWidth(ImGui::CalcItemWidth() - ClearWidth);
    bool bChanged = TextField(Id, Text, IconLabel(EUIIcon::Search, Hint));
    if (ImGui::IsItemActive())
    {
        // Up and Down choose in the list below, and the keyboard stays here
        ImGui::GetCurrentContext()->ActiveIdUsingNavDirMask |= (1 << ImGuiDir_Up) | (1 << ImGuiDir_Down);
    }
    if (bHasText)
    {
        ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
        ImGui::PushID(LUIImGuiLibrary::Begin(Id), LUIImGuiLibrary::End(Id));
        if (IconButton(EUIIcon::X, "Clear the search"))
        {
            Text.Clear();
            bChanged = true;
        }
        ImGui::PopID();
    }
    return bChanged;
}

bool LUILibrary::TakeBackOnEscape(const FString& Label, int32& Value, int32 Before)
{
    ImGuiStorage& Storage = *ImGui::GetStateStorage();
    const ImGuiID Id = ImGui::GetID(Label.GetCStr());
    if (ImGui::IsItemActivated())
    {
        Storage.SetInt(Id, Before);
    }
    if (ImGui::IsItemActive())
    {
        LUILibrary::HoldShortcut("Esc");
    }
    if (!ImGui::IsItemDeactivated() || !ImGui::IsKeyPressed(ImGuiKey_Escape, false))
    {
        return false;
    }
    Value = Storage.GetInt(Id, Value);
    return true;
}

bool LUILibrary::TakeBackOnEscape(const FString& Label, float& Value, float Before)
{
    int32 Bits = std::bit_cast<int32>(Value);
    const bool bBack = TakeBackOnEscape(Label, Bits, std::bit_cast<int32>(Before));
    Value = std::bit_cast<float>(Bits);
    return bBack;
}

bool LUILibrary::TakeBackOnEscape(const FString& Label, FColor& Value, FColor Before)
{
    int32 Bits = std::bit_cast<int32>(Value);
    const bool bBack = TakeBackOnEscape(Label, Bits, std::bit_cast<int32>(Before));
    Value = std::bit_cast<FColor>(Bits);
    return bBack;
}

bool LUILibrary::DragInt(FStringView Id, int32& Value, int32 Min, int32 Max, FUISite Site)
{
    const FUIRecordScope Record("DragInt", Id, "Field, Text, FramePadding, Rounding, TextSize", Site);
    const FString Label = FString::Format("##{}", Id);
    const bool bLimited = Min != INT32_MIN || Max != INT32_MAX;
    const int32 Before = Value;
    const bool bChanged = ImGui::DragInt(
        Label.GetCStr(), &Value, 0.2f, Min, Max, "%d", bLimited ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None);
    return TakeBackOnEscape(Label, Value, Before) || bChanged;
}

bool LUILibrary::ColorField(FStringView Id, FColor& Value, FUISite Site)
{
    const FUIRecordScope Record("ColorField", Id, "Field, Line, FramePadding, Rounding", Site);
    const FString Label = FString::Format("##{}", Id);
    ImVec4 Channels = LUIImGuiLibrary::ToVec4(Value);
    const FColor Before = Value;
    const bool bChanged =
        ImGui::ColorEdit4(Label.GetCStr(), &Channels.x, ImGuiColorEditFlags_Uint8 | ImGuiColorEditFlags_AlphaBar);
    Value = bChanged ? LUIImGuiLibrary::FromVec4(Channels) : Value;
    return TakeBackOnEscape(Label, Value, Before) || bChanged;
}

bool LUILibrary::DragFloat(FStringView Id, float& Value, const FUIDragFloat& Options, FUISite Site)
{
    const FUIRecordScope Record("DragFloat", Id, "Field, Text, FramePadding, Rounding, TextSize", Site);
    const FString Label = FString::Format("##{}", Id);

    // A small value shows its first digits, such as 0.001, which the decimals alone would hide
    const float Size = LMathLibrary::Abs(Value);
    const bool bSmall = Size >= SmallestShown && Size < SmallBelow;
    const FString Number = bSmall ? FString("%.3g") : FString::Format("%.{}f", Options.Decimals);

    // The number matters more than its unit, which goes where both do not fit
    char Shown[64];
    ImFormatString(Shown, sizeof(Shown), Number.GetCStr(), Value);
    const float Room = ImGui::CalcItemWidth() - ImGui::GetStyle().FramePadding.x * 2.0f;
    const bool bUnit = !Options.Unit.IsEmpty() && MeasureText(FString::Format("{} {}", Shown, Options.Unit)) <= Room;
    const FString Format = bUnit ? FString::Format("{} {}", Number, Options.Unit) : Number;
    const bool bLimited = Options.Min > -3.0e38f || Options.Max < 3.0e38f;
    const float Before = Value;
    bool bChanged = ImGui::DragFloat(Label.GetCStr(), &Value, Options.Speed, Options.Min, Options.Max, Format.GetCStr(), bLimited ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None);
    bChanged = TakeBackOnEscape(Label, Value, Before) || bChanged;
    if (Options.Edge.A > 0)
    {
        const ImVec2 Min = ImGui::GetItemRectMin();
        const ImVec2 Max = ImGui::GetItemRectMax();
        ImGui::GetWindowDrawList()->AddRectFilled(Min, ImVec2(Min.x + Scaled(2.0f), Max.y), LUIImGuiLibrary::ToU32(Options.Edge), ImGui::GetStyle().FrameRounding, ImDrawFlags_RoundCornersLeft);
    }
    return bChanged;
}

bool LUILibrary::SliderFloat(FStringView Id, float& Value, float Min, float Max, int32 Decimals, bool bShowNumber, FUISite Site)
{
    const FUIRecordScope Record("SliderFloat", Id, "Field, Accent, Text, FramePadding, Rounding", Site);
    const FString Label = FString::Format("##{}", Id);
    const FString Format = FString::Format("%.{}f", Decimals);
    const float Before = Value;
    ImGui::PushStyleColor(ImGuiCol_Text, bShowNumber ? ImGui::GetColorU32(ImGuiCol_Text) : IM_COL32(0, 0, 0, 0));
    const bool bChanged =
        ImGui::SliderFloat(Label.GetCStr(), &Value, Min, Max, Format.GetCStr(), ImGuiSliderFlags_AlwaysClamp);
    ImGui::PopStyleColor();
    return TakeBackOnEscape(Label, Value, Before) || bChanged;
}

bool LUILibrary::ColorHexField(FStringView Id, FColor& Value)
{
    // The swatch opens a picker; the text takes "#RRGGBB" or "#RRGGBBAA"
    ImGui::PushID(LUIImGuiLibrary::Begin(Id), LUIImGuiLibrary::End(Id));
    bool bChanged = false;
    const float Width = ImGui::CalcItemWidth();
    const float Swatch = ImGui::GetFrameHeight();
    ImVec4 Channels = LUIImGuiLibrary::ToVec4(Value);
    if (ImGui::ColorButton("##Swatch", Channels, ImGuiColorEditFlags_AlphaPreviewHalf, ImVec2(Swatch, Swatch)))
    {
        ImGui::OpenPopup("##Picker");
    }
    if (ImGui::BeginPopup("##Picker"))
    {
        if (ImGui::ColorPicker4("##Wheel", &Channels.x, ImGuiColorEditFlags_Uint8 | ImGuiColorEditFlags_AlphaBar))
        {
            Value = LUIImGuiLibrary::FromVec4(Channels);
            bChanged = true;
        }
        ImGui::EndPopup();
    }
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
    ImGui::SetNextItemWidth(LMathLibrary::Max(Width - Swatch - ImGui::GetStyle().ItemInnerSpacing.x, 1.0f));
    FUIValueField Options;
    Options.Font = EUIFont::Mono;
    Options.Check = [](FStringView Typed) -> TResult<void>
    {
        return FColor::FromText(Typed.TrimStartAndEnd()).IsSet() ? TResult<void>() : MakeError("Write #RRGGBB or #RRGGBBAA.");
    };
    // A color that is not seen through needs no last two digits, as leaving them out means the same
    const FString Before = Value.A == 255 ? Value.ToText().Left(7) : Value.ToText();
    FString Text = Before;
    if (ValueField("Hex", Text, Options) == EUIFieldEvent::Submitted && Text != Before)
    {
        Value = FColor::FromText(Text.View().TrimStartAndEnd()).Get(Value);
        bChanged = true;
    }
    ImGui::PopID();
    return bChanged;
}
