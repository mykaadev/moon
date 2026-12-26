#include "UI/UIInspector/Widgets/WUIInspectorPanelWidget.h"

#include "Core/Commands/Types/CommandsTypes.h"
#include "Platform/Libraries/LCodeEditorLibrary.h"
#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Objects/MUIWidgetRecorder.h"
#include "UI/Types/FUIColumn.h"
#include "UI/Types/FUIStyle.h"
#include "UI/UIInspector/Libraries/LUIInspectorLibrary.h"
#include "UI/UIInspector/Tools/MUIInspectorTool.h"

#include <imgui.h>
#include <imgui_internal.h>

WUIInspectorPanelWidget::WUIInspectorPanelWidget(MUIInspectorTool& InTool)
    : Tool(InTool)
{
}

void WUIInspectorPanelWidget::Draw()
{
    const FUIInspectorData& Data = Tool.GetData();
    const TArrayView<const FUIWidgetRecord> Widgets = Tool.GetLastFrame();

    // While picking, the widget under the mouse shows in the tree and the facts
    const ImVec2 Position = ImGui::GetWindowPos();
    const ImVec2 Size = ImGui::GetWindowSize();
    const ImVec2 Mouse = ImGui::GetMousePos();
    const bool bMouseOnPanel =
        Mouse.x >= Position.x && Mouse.x < Position.x + Size.x && Mouse.y >= Position.y && Mouse.y < Position.y + Size.y;
    const TOptional<FVector2> MouseOutside = bMouseOnPanel || !ImGui::IsMousePosValid() ? TOptional<FVector2>() : LUIImGuiLibrary::FromVec2(Mouse);
    const TArray<int32> Picked = LUIInspectorLibrary::FindPicked(Data, Widgets);
    const TArray<int32> Shown = LUIInspectorLibrary::GetShown(Data, Widgets, Picked, MouseOutside);
    Tool.SetShown(Shown.IsEmpty() ? nullptr : &Widgets[Shown.Last()]);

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
        DrawPickLayer(Widgets, Shown, bMouseOnPanel);
    }
}

void WUIInspectorPanelWidget::OpenCode(FStringView File, int32 Line) const
{
    const TResult<FString> Opened = Tool.OpenCode(File, Line);
    LUILibrary::Notify(Opened.IsError() ? EUINotify::Error : EUINotify::Info, Opened.IsError() ? Opened.GetError().Message : Opened.GetValue());
}

void WUIInspectorPanelWidget::DrawToolbar()
{
    const FUIInspectorData& Data = Tool.GetData();
    // Pick on the left, lit while a pick goes on; Open Code on the right, for the widget shown
    if (LUILibrary::ToolButton("Pick", EUIIcon::MousePointer, Data.bPicking ? EUITone::Accent : EUITone::Normal))
    {
        Tool.TogglePick();
    }
    LUILibrary::Tooltip("Pick (Ctrl Shift C)\nPoint at any widget and click it. Esc cancels.");
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetButtonWidth("Open Code", EUIIcon::Code));
    const bool bShown = Data.ShownLine != 0;
    bool bOpen = false;
    {
        const MUIDisabledScope Disabled(!bShown);
        bOpen = LUILibrary::Button("Open Code", EUIButton::Secondary, EUIIcon::Code);
    }
    if (bShown && LUILibrary::IsHovered())
    {
        LUILibrary::Tooltip(FString::Format("Open Code (Ctrl Shift O)\n{}:{} in {}", LUIInspectorLibrary::GetShortFile(Data.ShownFile), Data.ShownLine,
            LCodeEditorLibrary::GetName(Tool.GetSettings())));
    }
    if (bOpen)
    {
        const TResult<FCommandResult> Opened = Tool.RunCode();
        LUILibrary::Notify(Opened.IsError() ? EUINotify::Error : EUINotify::Info, Opened.IsError() ? Opened.GetError().Message : Opened.GetValue().Message);
    }
}

int32 WUIInspectorPanelWidget::DrawTree(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Shown)
{
    // Rows for every window and, in rows holding the pick, their children
    static constexpr float LevelStep = 14.0f;
    FUIColumn Columns[1];
    Columns[0].Label = "Widget";
    const TArray<FUIInspectorRow> Rows = LUIInspectorLibrary::GetRows(Tool.GetData(), Widgets, Shown);
    if (Shown.IsEmpty())
    {
        LUILibrary::Text("Click Pick, then any widget.", EUITone::Faint);
    }
    if (Rows.IsEmpty())
    {
        return -1;
    }
    const float Height = LMathLibrary::Min(LUILibrary::GetTableHeight(Rows.Num(), false), LUILibrary::Scaled(260.0f));
    if (!LUILibrary::BeginTable("WidgetPath", Columns, Height, false))
    {
        return -1;
    }
    int32 Hovered = -1;
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        const FUIInspectorRow& Row = Rows[Index];
        const FUIWidgetRecord& Widget = Widgets[Row.Widget];
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        if (LUILibrary::SelectableRow(FString::Format("Row.{}", Index), Row.bSelected))
        {
            const TArray<int32> Path = LUIInspectorLibrary::GetPathTo(Widgets, Row.Widget);
            Tool.Pick(Widgets, Path);
        }
        if (ImGui::IsItemHovered())
        {
            Hovered = Row.Widget;
        }
        if (Tool.TakeReveal(Row))
        {
            LUILibrary::RevealLast();
        }
        LUILibrary::Tooltip(FString::Format("{} {}\n{}:{}", Widget.Type, Widget.Id, LUIInspectorLibrary::GetShortFile(Widget.Site.File), Widget.Site.Line));
        LUILibrary::IndentGuides(Row.Depth, LevelStep);
        LUILibrary::Indent(static_cast<float>(Row.Depth) * LevelStep);
        if (Row.bHasChildren)
        {
            if (LUILibrary::IconButton(Row.bOpen ? EUIIcon::ChevronDown : EUIIcon::ChevronRight, Row.bOpen ? "Fold" : "Unfold"))
            {
                Tool.ToggleFold(Row);
            }
            LUILibrary::SameLine(2.0f);
        }
        else
        {
            LUILibrary::Indent(LUILibrary::GetFieldHeight() / LUILibrary::Scaled(1.0f) + 2.0f);
        }
        LUILibrary::Icon(LUIInspectorLibrary::GetTypeIcon(Widget.Type), Colors.TypeWidget);
        LUILibrary::SameLine(6.0f);
        LUILibrary::Text(Widget.Type, EUITone::Muted);
        LUILibrary::SameLine(6.0f);
        LUILibrary::TextInFont(Widget.Id, EUIFont::MonoSmall);
        if (!Row.bHasChildren)
        {
            LUILibrary::Unindent(LUILibrary::GetFieldHeight() / LUILibrary::Scaled(1.0f) + 2.0f);
        }
        LUILibrary::Unindent(static_cast<float>(Row.Depth) * LevelStep);
    }
    LUILibrary::EndTable();
    return Hovered;
}

void WUIInspectorPanelWidget::DrawPickLayer(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Under, bool bMouseOnPanel)
{
    // Esc ends the pick and nothing else, and the game gets no keys meanwhile
    LUILibrary::HoldShortcut("Esc");
    ImGui::SetNextFrameWantCaptureKeyboard(true);
    if (LUILibrary::IsShortcutPressed("Esc", true))
    {
        Tool.EndPick();
        return;
    }

    // A transparent window in front takes clicks meant for widgets below
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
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
        Tool.Pick(Widgets, Under);
    }
    ImGui::End();
}

void WUIInspectorPanelWidget::DrawHighlight(const FUIWidgetRecord& Widget)
{
    // The box filled faintly inside its padding, the padding as a stronger band, a line around it
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FStringView PaddingToken = LUIInspectorLibrary::FindPaddingToken(Widget);
    const FVector2 Padding = PaddingToken.IsEmpty() ? FVector2::Zero() : LUIInspectorLibrary::GetPadding(PaddingToken, LUILibrary::GetStyle().Metrics);
    const ImVec2 Min = LUIImGuiLibrary::ToVec2(Widget.Min);
    const ImVec2 Max = LUIImGuiLibrary::ToVec2(Widget.Max);
    const float PadX = LMathLibrary::Min(LUILibrary::Scaled(Padding.X), (Max.x - Min.x) * 0.5f);
    const float PadY = LMathLibrary::Min(LUILibrary::Scaled(Padding.Y), (Max.y - Min.y) * 0.5f);
    const ImU32 Band = LUIImGuiLibrary::ToU32(Colors.TypeWidget.WithAlpha(92));
    ImDrawList* const DrawList = ImGui::GetForegroundDrawList(ImGui::GetMainViewport());
    DrawList->AddRectFilled(ImVec2(Min.x, Min.y), ImVec2(Max.x, Min.y + PadY), Band);
    DrawList->AddRectFilled(ImVec2(Min.x, Max.y - PadY), ImVec2(Max.x, Max.y), Band);
    DrawList->AddRectFilled(ImVec2(Min.x, Min.y + PadY), ImVec2(Min.x + PadX, Max.y - PadY), Band);
    DrawList->AddRectFilled(ImVec2(Max.x - PadX, Min.y + PadY), ImVec2(Max.x, Max.y - PadY), Band);
    DrawList->AddRectFilled(ImVec2(Min.x + PadX, Min.y + PadY), ImVec2(Max.x - PadX, Max.y - PadY), LUIImGuiLibrary::ToU32(Colors.TypeWidget.WithAlpha(36)));
    DrawList->AddRect(Min, Max, LUIImGuiLibrary::ToU32(Colors.TypeWidget));

    // The label above the box, or below it at the top of the window: the type, then the id
    const float Gap = LUILibrary::Scaled(6.0f);
    const float LabelHeight = LUILibrary::Scaled(17.0f);
    ImVec2 TypeSize;
    {
        const MUIFontScope Font(EUIFont::Text);
        TypeSize = ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Widget.Type), LUIImGuiLibrary::End(Widget.Type));
    }
    ImVec2 IdSize;
    {
        const MUIFontScope Font(EUIFont::MonoSmall);
        IdSize = ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Widget.Id), LUIImGuiLibrary::End(Widget.Id));
    }
    const float LabelWidth = Gap * 2.0f + TypeSize.x + (Widget.Id.IsEmpty() ? 0.0f : Gap + IdSize.x);
    const ImVec2 Screen = ImGui::GetMainViewport()->Size;
    const float LabelX = LMathLibrary::Max(LUILibrary::Scaled(2.0f), LMathLibrary::Min(Min.x, Screen.x - LabelWidth - LUILibrary::Scaled(2.0f)));
    const float LabelY = Min.y >= LabelHeight + LUILibrary::Scaled(3.0f) ? Min.y - LabelHeight - LUILibrary::Scaled(2.0f) : Max.y + LUILibrary::Scaled(3.0f);
    const ImVec2 LabelMin(LabelX, LabelY);
    const ImVec2 LabelMax(LabelX + LabelWidth, LabelY + LabelHeight);
    const float Rounding = LUILibrary::Scaled(3.0f);
    DrawList->AddRectFilled(LabelMin, LabelMax, LUIImGuiLibrary::ToU32(Colors.OnAccent), Rounding);
    DrawList->AddRect(LabelMin, LabelMax, LUIImGuiLibrary::ToU32(Colors.TypeWidget), Rounding);
    {
        const MUIFontScope Font(EUIFont::Text);
        DrawList->AddText(ImVec2(LabelX + Gap, LabelY + (LabelHeight - TypeSize.y) * 0.5f), LUIImGuiLibrary::ToU32(Colors.TextMuted),
            LUIImGuiLibrary::Begin(Widget.Type), LUIImGuiLibrary::End(Widget.Type));
    }
    if (!Widget.Id.IsEmpty())
    {
        const MUIFontScope Font(EUIFont::MonoSmall);
        DrawList->AddText(ImVec2(LabelX + Gap * 2.0f + TypeSize.x, LabelY + (LabelHeight - IdSize.y) * 0.5f), LUIImGuiLibrary::ToU32(Colors.Text),
            LUIImGuiLibrary::Begin(Widget.Id), LUIImGuiLibrary::End(Widget.Id));
    }
}

void WUIInspectorPanelWidget::DrawFacts(const FUIWidgetRecord& Widget) const
{
    // A label and value table of the widget's facts
    FUIColumn Columns[2];
    Columns[0].Label = "Fact";
    Columns[0].Width = 88.0f;
    Columns[1].Label = "Value";
    const FStringView PaddingToken = LUIInspectorLibrary::FindPaddingToken(Widget);
    const bool bAsset = !Widget.AssetFile.IsEmpty();
    const int32 Rows = 3 + (PaddingToken.IsEmpty() ? 0 : 1) + Widget.Facts.Num() + (bAsset ? 1 : 0);
    if (!LUILibrary::BeginTable("Facts", Columns, LUILibrary::GetTableHeight(Rows, false), false))
    {
        return;
    }
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    LUILibrary::TableRow();
    LUILibrary::TableColumn();
    LUILibrary::Swatch(Colors.TypeWidget);
    LUILibrary::SameLine(6.0f);
    LUILibrary::Text("Box", EUITone::Muted);
    LUILibrary::TableColumn();
    LUILibrary::TextInFont(FString::Format("{:.0f}, {:.0f} · {:.0f} × {:.0f}", Widget.Min.X, Widget.Min.Y, Widget.Max.X - Widget.Min.X,
                        Widget.Max.Y - Widget.Min.Y),
        EUIFont::MonoSmall);
    LUILibrary::Tooltip("Position and size in screen pixels");

    if (!PaddingToken.IsEmpty())
    {
        const FVector2 Padding = LUIInspectorLibrary::GetPadding(PaddingToken, LUILibrary::GetStyle().Metrics);
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        LUILibrary::Swatch(Colors.TypeWidget.WithAlpha(92));
        LUILibrary::SameLine(6.0f);
        LUILibrary::Text("Padding", EUITone::Muted);
        LUILibrary::TableColumn();
        LUILibrary::TextInFont(FString::Format("{:g}, {:g}", Padding.X, Padding.Y), EUIFont::MonoSmall);
        LUILibrary::Tooltip(FString::Format("From {}", PaddingToken));
    }

    for (const FUIWidgetRecord::FFact& Fact : Widget.Facts)
    {
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        LUILibrary::Text(Fact.Name, EUITone::Muted);
        LUILibrary::TableColumn();
        LUILibrary::TextInFont(Fact.Value, EUIFont::MonoSmall);
        LUILibrary::Tooltip(Fact.Value);
    }

    LUILibrary::TableRow();
    LUILibrary::TableColumn();
    LUILibrary::Text("State", EUITone::Muted);
    LUILibrary::TableColumn();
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
            LUILibrary::SameLine(4.0f);
        }
        LUILibrary::Tag(Words[Index], Index == 2 ? EUITone::Quiet : EUITone::Accent);
        LUILibrary::Tooltip(Tips[Index]);
        bAny = true;
    }
    if (!bAny)
    {
        LUILibrary::Text("–", EUITone::Faint);
        LUILibrary::Tooltip("Not hovered, active, disabled or focused");
    }

    if (bAsset)
    {
        DrawCodeRow("Asset", Widget.AssetFile, Widget.AssetLine);
    }
    DrawCodeRow(bAsset ? "Drawn by" : "Code", Widget.Site.File, Widget.Site.Line);
    LUILibrary::EndTable();
}

void WUIInspectorPanelWidget::DrawCodeRow(FStringView Label, FStringView File, int32 Line) const
{
    LUILibrary::TableRow();
    LUILibrary::TableColumn();
    LUILibrary::Text(Label, EUITone::Muted);
    LUILibrary::TableColumn();
    const FStringView ShortFile = LUIInspectorLibrary::GetShortFile(File);
    const int32 Slash = ShortFile.FindLast("/");
    const bool bOpen = LUILibrary::Link(FString::Format("{}:{}", Slash == IndexNone ? ShortFile : ShortFile.RightChop(Slash + 1), Line));
    LUILibrary::Tooltip(FString::Format("{}:{}", ShortFile, Line));
    if (bOpen)
    {
        OpenCode(File, Line);
    }
}

void WUIInspectorPanelWidget::DrawStyle(const FUIWidgetRecord& Widget)
{
    // A header with Reset All when edited, then a row per token
    const FUIInspectorData& Data = Tool.GetData();
    const FUIStyle& Style = LUILibrary::GetStyle();
    const TArray<FStringView> Tokens = LUIInspectorLibrary::GetTokens(Widget);
    if (!Data.TokenEdits.IsEmpty())
    {
        LUILibrary::AlignToFields();
    }
    LUILibrary::SectionLabel("Style");
    LUILibrary::Tooltip("Style\nChanges show at once and are never written to the theme.");
    if (!Data.TokenEdits.IsEmpty())
    {
        LUILibrary::SameLine();
        LUILibrary::AlignRight(LUILibrary::GetButtonWidth("Reset All"));
        if (LUILibrary::Button("Reset All", EUIButton::Ghost))
        {
            Tool.ResetTokens();
        }
        LUILibrary::Tooltip("Reset All\nEvery token back to its value.");
    }
    if (Tokens.IsEmpty())
    {
        LUILibrary::Text("No style of its own.", EUITone::Faint);
        return;
    }
    if (!LUILibrary::BeginProperties("Style"))
    {
        return;
    }
    for (const FStringView Token : Tokens)
    {
        const TOptional<FString> Value = LUIInspectorLibrary::GetTokenText(Style, Token);
        if (!Value.IsSet())
        {
            continue;
        }
        const FString* const Original = Data.TokenOriginals.Find(FString(Token));
        const FString Default = Original != nullptr ? *Original : Value.GetValue();
        FString Text = LUIInspectorLibrary::GetTokenEdit(Data, Style, Token);
        FUIStyle Check = Style;
        const bool bValid = LUIInspectorLibrary::SetToken(Check, Token, Text);
        const bool bChanged = LUIInspectorLibrary::IsTokenChanged(Data, Token);
        LUILibrary::Property(Token, bChanged);
        LUILibrary::Tooltip(FString::Format("{}\nDefault {}", Token, Default));
        if (const TOptional<FColor> Color = LUIInspectorLibrary::GetTokenColor(Style, Token); Color.IsSet())
        {
            LUILibrary::Swatch(Color.GetValue());
            LUILibrary::SameLine(6.0f);
        }
        LUILibrary::SetNextWidth(-(LUILibrary::GetFieldHeight() + LUILibrary::Scaled(4.0f)));
        if (LUILibrary::TextField(FString::Format("Token.{}", Token), Text, "", EUIFont::MonoSmall, bValid ? EUITone::Normal : EUITone::Error))
        {
            Tool.EditToken(Token, Text);
        }
        if (bChanged || !bValid)
        {
            LUILibrary::SameLine(4.0f);
            if (LUILibrary::IconButton(EUIIcon::RotateCcw, FString::Format("Reset to {}", Default)))
            {
                Tool.ResetToken(Token);
            }
        }
    }
    LUILibrary::EndProperties();
}
