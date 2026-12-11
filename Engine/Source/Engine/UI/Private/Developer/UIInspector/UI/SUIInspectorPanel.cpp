#include "Developer/UIInspector/UI/SUIInspectorPanel.h"

#include "Developer/UIInspector/Library/FUIInspector.h"
#include "UI/Data/FUIColumn.h"
#include "UI/Data/FUIStyle.h"
#include "UI/Library/FUIImGui.h"
#include "UI/MUIContext.h"
#include "UI/MUIWidgetRecorder.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIScopes.h"

#include <imgui.h>
#include <imgui_internal.h>

void SUIInspectorPanel::Draw()
{
    MUIWidgetRecorder* const Recorder = FUIInspector::FindRecorder();
    if (Recorder == nullptr)
    {
        return;
    }
    Recorder->Start();
    const TArrayView<const FUIWidgetRecord> Widgets = Recorder->GetLastFrame();

    // Changed tokens hold over other changes to the style, such as a new density
    FUIStyle Style = SUI::GetStyle();
    if (FUIInspector::ApplyTokenEdits(Data, Style))
    {
        FUIInspector::FindContext()->SetStyle(Style);
    }

    // While picking, the widget under the mouse shows in the tree and the facts, unless the mouse is on this panel
    const ImVec2 Position = ImGui::GetWindowPos();
    const ImVec2 Size = ImGui::GetWindowSize();
    PanelMin = FUIImGui::FromVec2(Position);
    PanelMax = FVector2{Position.x + Size.x, Position.y + Size.y};
    const ImVec2 Mouse = ImGui::GetMousePos();
    const bool bMouseOnPanel = Mouse.x >= PanelMin.X && Mouse.x < PanelMax.X && Mouse.y >= PanelMin.Y && Mouse.y < PanelMax.Y;
    const TOptional<FVector2> MouseOutside = bMouseOnPanel || !ImGui::IsMousePosValid() ? TOptional<FVector2>() : FUIImGui::FromVec2(Mouse);
    const TArray<int32> Picked = FUIInspector::FindPicked(Data, Widgets);
    const TArray<int32> Shown = FUIInspector::GetShown(Data, Widgets, Picked, MouseOutside);
    FUIInspector::SetShown(Data, Shown.IsEmpty() ? nullptr : &Widgets[Shown.Last()]);

    DrawToolbar();
    const int32 HoveredRow = DrawTree(Widgets, Shown);
    if (!Shown.IsEmpty())
    {
        DrawFacts(Widgets[Shown.Last()]);
        DrawStyle(Widgets[Shown.Last()]);
    }
    if (HoveredRow != -1 || !Shown.IsEmpty())
    {
        DrawHighlight(Widgets[HoveredRow != -1 ? HoveredRow : Shown.Last()]);
    }
    if (Data.bPicking)
    {
        DrawPickLayer(Widgets, Shown);
    }
}

void SUIInspectorPanel::OpenCode(FStringView File, int32 Line)
{
    const TResult<FString> Opened = FUIInspector::OpenCode(File, Line);
    SUI::Notify(Opened.IsError() ? EUINotify::Error : EUINotify::Info, Opened.IsError() ? Opened.GetError().Message : Opened.GetValue());
}

void SUIInspectorPanel::DrawToolbar()
{
    // Pick on the left, lit while a pick goes on; Open Code on the right, for the widget shown
    if (SUI::ToolButton("Pick", EUIIcon::MousePointer, Data.bPicking ? EUITone::Accent : EUITone::Normal))
    {
        Data.bPicking = !Data.bPicking;
    }
    SUI::Tooltip("Pick (Ctrl Shift C)\nPoint at any widget and click it. Esc cancels.");
    SUI::SameLine();
    SUI::AlignRight(SUI::GetButtonWidth("Open Code", EUIIcon::Code));
    const bool bShown = Data.ShownLine != 0;
    bool bOpen = false;
    {
        const SUIDisabledScope Disabled(!bShown);
        bOpen = SUI::Button("Open Code", EUIButton::Secondary, EUIIcon::Code);
    }
    if (bShown)
    {
        SUI::Tooltip(FString::Format("Open Code (Ctrl Shift O)\n{}:{} in {}", FUIInspector::GetShortFile(Data.ShownFile), Data.ShownLine,
            FUIInspector::GetCodeEditorName()));
    }
    if (bOpen)
    {
        OpenCode(Data.ShownFile, Data.ShownLine);
    }
}

int32 SUIInspectorPanel::DrawTree(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Shown)
{
    // Every window, and inside each row that holds the picked widget its children: a fold arrow,
    // the kind's icon, the kind and the id
    static constexpr float LevelStep = 14.0f;
    static constexpr FUIColumn Columns[] = {{.Label = "Widget"}};
    const TArray<FUIInspectorRow> Rows = FUIInspector::GetRows(Data, Widgets, Shown);
    if (Shown.IsEmpty())
    {
        SUI::Text("Click Pick, then any widget.", EUITone::Faint);
    }
    if (Rows.IsEmpty())
    {
        return -1;
    }
    const float Height = FMath::Min(SUI::GetTableHeight(Rows.Num(), false), SUI::Scaled(260.0f));
    if (!SUI::BeginTable("WidgetPath", Columns, Height, false))
    {
        return -1;
    }
    int32 Hovered = -1;
    const FUIColors& Colors = SUI::GetStyle().Colors;
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        const FUIInspectorRow& Row = Rows[Index];
        const FUIWidgetRecord& Widget = Widgets[Row.Widget];
        SUI::TableRow();
        SUI::TableColumn();
        if (SUI::SelectableRow(FString::Format("Row.{}", Index), Row.bSelected))
        {
            const TArray<int32> Path = FUIInspector::GetPathTo(Widgets, Row.Widget);
            FUIInspector::Pick(Data, Widgets, Path);
        }
        if (ImGui::IsItemHovered())
        {
            Hovered = Row.Widget;
        }
        if (FUIInspector::TakeReveal(Data, Row))
        {
            SUI::RevealLast();
        }
        SUI::Tooltip(FString::Format("{} {}\n{}:{}", Widget.Kind, Widget.Id, FUIInspector::GetShortFile(Widget.Site.File), Widget.Site.Line));
        SUI::IndentGuides(Row.Depth, LevelStep);
        SUI::Indent(static_cast<float>(Row.Depth) * LevelStep);
        if (Row.bHasChildren)
        {
            if (SUI::IconButton(Row.bOpen ? EUIIcon::ChevronDown : EUIIcon::ChevronRight, Row.bOpen ? "Fold" : "Unfold"))
            {
                FUIInspector::ToggleFold(Data, Row);
            }
            SUI::SameLine(2.0f);
        }
        else
        {
            SUI::Indent(SUI::GetFieldHeight() / SUI::Scaled(1.0f) + 2.0f);
        }
        SUI::Icon(FUIInspector::GetKindIcon(Widget.Kind), Colors.KindWidget);
        SUI::SameLine(6.0f);
        SUI::Text(Widget.Kind, EUITone::Muted);
        SUI::SameLine(6.0f);
        SUI::TextInFont(Widget.Id, EUIFont::MonoSmall);
        if (!Row.bHasChildren)
        {
            SUI::Unindent(SUI::GetFieldHeight() / SUI::Scaled(1.0f) + 2.0f);
        }
        SUI::Unindent(static_cast<float>(Row.Depth) * LevelStep);
    }
    SUI::EndTable();
    return Hovered;
}

void SUIInspectorPanel::DrawPickLayer(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Under)
{
    // Esc ends the pick and nothing else, such as a game playing in the editor; the game gets no keys while it lasts
    SUI::HoldShortcut("Esc");
    ImGui::SetNextFrameWantCaptureKeyboard(true);
    if (SUI::IsShortcutPressed("Esc", true))
    {
        Data.bPicking = false;
        return;
    }

    // A window with no background in front of all others takes the clicks meant for the widgets
    // below; over this panel the mouse passes through, so its own tools still work
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    const ImVec2 Mouse = ImGui::GetMousePos();
    const bool bMouseOnPanel = Mouse.x >= PanelMin.X && Mouse.x < PanelMax.X && Mouse.y >= PanelMin.Y && Mouse.y < PanelMax.Y;
    ImGuiWindowFlags Flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove
        | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing;
    if (bMouseOnPanel)
    {
        Flags |= ImGuiWindowFlags_NoMouseInputs;
    }
    ImGui::SetNextWindowPos(Viewport->Pos);
    ImGui::SetNextWindowSize(Viewport->Size);
    ImGui::SetNextWindowViewport(Viewport->ID);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("##UIInspectorPick", nullptr, Flags);
    ImGui::PopStyleVar(2);
    ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    ImGui::SetCursorScreenPos(Viewport->Pos);
    if (ImGui::InvisibleButton("Pick", Viewport->Size) && !Under.IsEmpty())
    {
        FUIInspector::Pick(Data, Widgets, Under);
    }
    ImGui::End();
}

void SUIInspectorPanel::DrawHighlight(const FUIWidgetRecord& Widget)
{
    // The box filled faintly inside its padding, the padding as a stronger band, a line around it
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FStringView PaddingToken = FUIInspector::FindPaddingToken(Widget);
    const FVector2 Padding = PaddingToken.IsEmpty() ? FVector2::Zero() : FUIInspector::GetPadding(PaddingToken, SUI::GetStyle().Metrics);
    const ImVec2 Min = FUIImGui::ToVec2(Widget.Min);
    const ImVec2 Max = FUIImGui::ToVec2(Widget.Max);
    const float PadX = FMath::Min(SUI::Scaled(Padding.X), (Max.x - Min.x) * 0.5f);
    const float PadY = FMath::Min(SUI::Scaled(Padding.Y), (Max.y - Min.y) * 0.5f);
    const ImU32 Band = FUIImGui::ToU32(Colors.KindWidget.WithAlpha(92));
    ImDrawList* const DrawList = ImGui::GetForegroundDrawList(ImGui::GetMainViewport());
    DrawList->AddRectFilled(ImVec2(Min.x, Min.y), ImVec2(Max.x, Min.y + PadY), Band);
    DrawList->AddRectFilled(ImVec2(Min.x, Max.y - PadY), ImVec2(Max.x, Max.y), Band);
    DrawList->AddRectFilled(ImVec2(Min.x, Min.y + PadY), ImVec2(Min.x + PadX, Max.y - PadY), Band);
    DrawList->AddRectFilled(ImVec2(Max.x - PadX, Min.y + PadY), ImVec2(Max.x, Max.y - PadY), Band);
    DrawList->AddRectFilled(ImVec2(Min.x + PadX, Min.y + PadY), ImVec2(Max.x - PadX, Max.y - PadY), FUIImGui::ToU32(Colors.KindWidget.WithAlpha(36)));
    DrawList->AddRect(Min, Max, FUIImGui::ToU32(Colors.KindWidget));

    // The label above the box, or below it at the top of the window: the kind, then the id
    const float Gap = SUI::Scaled(6.0f);
    const float LabelHeight = SUI::Scaled(17.0f);
    ImVec2 KindSize;
    {
        const SUIFontScope Font(EUIFont::Text);
        KindSize = ImGui::CalcTextSize(FUIImGui::Begin(Widget.Kind), FUIImGui::End(Widget.Kind));
    }
    ImVec2 IdSize;
    {
        const SUIFontScope Font(EUIFont::MonoSmall);
        IdSize = ImGui::CalcTextSize(FUIImGui::Begin(Widget.Id), FUIImGui::End(Widget.Id));
    }
    const float LabelWidth = Gap * 2.0f + KindSize.x + (Widget.Id.IsEmpty() ? 0.0f : Gap + IdSize.x);
    const ImVec2 Screen = ImGui::GetMainViewport()->Size;
    const float LabelX = FMath::Max(SUI::Scaled(2.0f), FMath::Min(Min.x, Screen.x - LabelWidth - SUI::Scaled(2.0f)));
    const float LabelY = Min.y >= LabelHeight + SUI::Scaled(3.0f) ? Min.y - LabelHeight - SUI::Scaled(2.0f) : Max.y + SUI::Scaled(3.0f);
    const ImVec2 LabelMin(LabelX, LabelY);
    const ImVec2 LabelMax(LabelX + LabelWidth, LabelY + LabelHeight);
    const float Rounding = SUI::Scaled(3.0f);
    DrawList->AddRectFilled(LabelMin, LabelMax, FUIImGui::ToU32(Colors.OnAccent), Rounding);
    DrawList->AddRect(LabelMin, LabelMax, FUIImGui::ToU32(Colors.KindWidget), Rounding);
    {
        const SUIFontScope Font(EUIFont::Text);
        DrawList->AddText(ImVec2(LabelX + Gap, LabelY + (LabelHeight - KindSize.y) * 0.5f), FUIImGui::ToU32(Colors.TextMuted),
            FUIImGui::Begin(Widget.Kind), FUIImGui::End(Widget.Kind));
    }
    if (!Widget.Id.IsEmpty())
    {
        const SUIFontScope Font(EUIFont::MonoSmall);
        DrawList->AddText(ImVec2(LabelX + Gap * 2.0f + KindSize.x, LabelY + (LabelHeight - IdSize.y) * 0.5f), FUIImGui::ToU32(Colors.Text),
            FUIImGui::Begin(Widget.Id), FUIImGui::End(Widget.Id));
    }
}

void SUIInspectorPanel::DrawFacts(const FUIWidgetRecord& Widget)
{
    // A label column and a value column: the box and padding with the colors of their marks on
    // the screen, more facts, the state as chips, the line of the file that lays it out and the line of code that drew it
    static constexpr FUIColumn Columns[] = {{.Label = "Fact", .Width = 88.0f}, {.Label = "Value"}};
    const FStringView PaddingToken = FUIInspector::FindPaddingToken(Widget);
    const bool bAsset = !Widget.AssetFile.IsEmpty();
    const int32 Rows = 3 + (PaddingToken.IsEmpty() ? 0 : 1) + Widget.Facts.Num() + (bAsset ? 1 : 0);
    if (!SUI::BeginTable("Facts", Columns, SUI::GetTableHeight(Rows, false), false))
    {
        return;
    }
    const FUIColors& Colors = SUI::GetStyle().Colors;
    SUI::TableRow();
    SUI::TableColumn();
    SUI::Swatch(Colors.KindWidget);
    SUI::SameLine(6.0f);
    SUI::Text("Box", EUITone::Muted);
    SUI::TableColumn();
    SUI::TextInFont(FString::Format("{:.0f}, {:.0f} · {:.0f} × {:.0f}", Widget.Min.X, Widget.Min.Y, Widget.Max.X - Widget.Min.X,
                        Widget.Max.Y - Widget.Min.Y),
        EUIFont::MonoSmall);
    SUI::Tooltip("Position and size in screen pixels");

    if (!PaddingToken.IsEmpty())
    {
        const FVector2 Padding = FUIInspector::GetPadding(PaddingToken, SUI::GetStyle().Metrics);
        SUI::TableRow();
        SUI::TableColumn();
        SUI::Swatch(Colors.KindWidget.WithAlpha(92));
        SUI::SameLine(6.0f);
        SUI::Text("Padding", EUITone::Muted);
        SUI::TableColumn();
        SUI::TextInFont(FString::Format("{:g}, {:g}", Padding.X, Padding.Y), EUIFont::MonoSmall);
        SUI::Tooltip(FString::Format("From {}", PaddingToken));
    }

    for (const FUIWidgetRecord::FFact& Fact : Widget.Facts)
    {
        SUI::TableRow();
        SUI::TableColumn();
        SUI::Text(Fact.Name, EUITone::Muted);
        SUI::TableColumn();
        SUI::TextInFont(Fact.Value, EUIFont::MonoSmall);
        SUI::Tooltip(Fact.Value);
    }

    SUI::TableRow();
    SUI::TableColumn();
    SUI::Text("State", EUITone::Muted);
    SUI::TableColumn();
    const bool bStates[] = {Widget.bHovered, Widget.bActive, Widget.bDisabled, Widget.bFocused};
    const FStringView Words[] = {"hovered", "active", "disabled", "focused"};
    const FStringView Tips[] = {"The mouse is over it", "Held down this frame", "Takes no input", "Has keyboard focus"};
    bool bAny = false;
    for (int32 Index = 0; Index < 4; ++Index)
    {
        if (!bStates[Index])
        {
            continue;
        }
        if (bAny)
        {
            SUI::SameLine(4.0f);
        }
        SUI::Tag(Words[Index], Index == 2 ? EUITone::Quiet : EUITone::Accent);
        SUI::Tooltip(Tips[Index]);
        bAny = true;
    }
    if (!bAny)
    {
        SUI::Text("–", EUITone::Faint);
        SUI::Tooltip("Not hovered, active, disabled or focused");
    }

    if (bAsset)
    {
        DrawCodeRow("Asset", Widget.AssetFile, Widget.AssetLine);
    }
    DrawCodeRow(bAsset ? "Drawn by" : "Code", Widget.Site.File, Widget.Site.Line);
    SUI::EndTable();
}

void SUIInspectorPanel::DrawCodeRow(FStringView Label, FStringView File, int32 Line)
{
    SUI::TableRow();
    SUI::TableColumn();
    SUI::Text(Label, EUITone::Muted);
    SUI::TableColumn();
    const FStringView ShortFile = FUIInspector::GetShortFile(File);
    const int32 Slash = ShortFile.FindLast("/");
    const bool bOpen = SUI::Link(FString::Format("{}:{}", Slash == IndexNone ? ShortFile : ShortFile.RightChop(Slash + 1), Line));
    SUI::Tooltip(FString::Format("{}:{}", ShortFile, Line));
    if (bOpen)
    {
        OpenCode(File, Line);
    }
}

void SUIInspectorPanel::DrawStyle(const FUIWidgetRecord& Widget)
{
    // A header with Reset All while anything is changed, then a row per token: a changed dot,
    // the name, a swatch for a color, the value's field (red while it writes no value) and a reset
    FUIStyle Style = SUI::GetStyle();
    const TArray<FStringView> Tokens = FUIInspector::GetTokens(Widget);
    if (!Data.TokenEdits.IsEmpty())
    {
        SUI::AlignToFields();
    }
    SUI::SectionLabel("Style");
    SUI::Tooltip("Style\nChanges show at once and are never written to the theme.");
    if (!Data.TokenEdits.IsEmpty())
    {
        SUI::SameLine();
        SUI::AlignRight(SUI::GetButtonWidth("Reset All"));
        if (SUI::Button("Reset All", EUIButton::Ghost))
        {
            FUIInspector::ResetTokens(Data, Style);
            FUIInspector::FindContext()->SetStyle(Style);
        }
        SUI::Tooltip("Reset All\nEvery token back to its value.");
    }
    if (Tokens.IsEmpty())
    {
        SUI::Text("No style of its own.", EUITone::Faint);
        return;
    }
    if (!SUI::BeginProperties("Style"))
    {
        return;
    }
    for (const FStringView Token : Tokens)
    {
        const TOptional<FString> Value = FUIInspector::GetTokenText(Style, Token);
        if (!Value.IsSet())
        {
            continue;
        }
        const FString* const Original = Data.TokenOriginals.Find(FString(Token));
        const FString Default = Original != nullptr ? *Original : Value.GetValue();
        FString Text = FUIInspector::GetTokenEdit(Data, Style, Token);
        FUIStyle Check = Style;
        const bool bValid = FUIInspector::SetToken(Check, Token, Text);
        const bool bChanged = FUIInspector::IsTokenChanged(Data, Token);
        SUI::Property(Token, bChanged);
        SUI::Tooltip(FString::Format("{}\nDefault {}", Token, Default));
        if (const TOptional<FColor> Color = FUIInspector::GetTokenColor(Style, Token); Color.IsSet())
        {
            SUI::Swatch(Color.GetValue());
            SUI::SameLine(6.0f);
        }
        SUI::SetNextWidth(-(SUI::GetFieldHeight() + SUI::Scaled(4.0f)));
        if (SUI::TextField(FString::Format("Token.{}", Token), Text, "", EUIFont::MonoSmall, bValid ? EUITone::Normal : EUITone::Error))
        {
            FUIInspector::EditToken(Data, Style, Token, Text);
        }
        if (bChanged || !bValid)
        {
            SUI::SameLine(4.0f);
            if (SUI::IconButton(EUIIcon::RotateCcw, FString::Format("Reset to {}", Default)))
            {
                FUIInspector::ResetToken(Data, Style, Token);
                FUIInspector::FindContext()->SetStyle(Style);
            }
        }
    }
    SUI::EndProperties();
}
