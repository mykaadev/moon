#include "Developer/UIInspector/UI/SUIInspectorPanel.h"

#include "Developer/UIInspector/Library/FUIInspector.h"
#include "UI/Data/FUIColumn.h"
#include "UI/Data/FUIStyle.h"
#include "UI/MUIWidgetRecorder.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIScopes.h"

void SUIInspectorPanel::Draw()
{
    MUIWidgetRecorder* const Recorder = FUIInspector::FindRecorder();
    if (Recorder == nullptr)
    {
        return;
    }
    Recorder->Start();
    const TArrayView<const FUIWidgetRecord> Widgets = Recorder->GetLastFrame();
    const TArray<int32> Picked = FUIInspector::FindPicked(Data, Widgets);
    DrawToolbar(Widgets, Picked);
    DrawTree(Widgets, Picked);
    if (!Picked.IsEmpty())
    {
        DrawFacts(Widgets[Picked.Last()]);
    }
}

void SUIInspectorPanel::DrawToolbar(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Picked)
{
    // Pick on the left, lit while a pick goes on; Open Code on the right, for the picked widget
    if (SUI::ToolButton("Pick", EUIIcon::MousePointer, Data.bPicking ? EUITone::Accent : EUITone::Normal))
    {
        Data.bPicking = !Data.bPicking;
    }
    SUI::Tooltip("Pick (Ctrl Shift C)\nPoint at any widget and click it. Esc cancels.");
    SUI::SameLine();
    SUI::AlignRight(SUI::GetButtonWidth("Open Code", EUIIcon::Code));
    {
        const SUIDisabledScope Disabled(Picked.IsEmpty());
        static_cast<void>(SUI::Button("Open Code", EUIButton::Secondary, EUIIcon::Code));
    }
    if (!Picked.IsEmpty())
    {
        const FUIWidgetRecord& Widget = Widgets[Picked[Picked.Num() - 1]];
        SUI::Tooltip(FString::Format("Open Code (Ctrl Shift O)\n{}:{}", FUIInspector::GetShortFile(Widget.Site.File), Widget.Site.Line));
    }
}

void SUIInspectorPanel::DrawTree(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Picked)
{
    // Every window, and inside each row that holds the picked widget its children: a fold arrow,
    // the kind's icon, the kind and the id
    static constexpr float LevelStep = 14.0f;
    static constexpr FUIColumn Columns[] = {{.Label = "Widget"}};
    const TArray<FUIInspectorRow> Rows = FUIInspector::GetRows(Data, Widgets, Picked);
    if (Picked.IsEmpty())
    {
        SUI::Text("Click Pick, then any widget.", EUITone::Faint);
    }
    if (Rows.IsEmpty())
    {
        return;
    }
    const float Height = FMath::Min(SUI::GetTableHeight(Rows.Num(), false), SUI::Scaled(260.0f));
    if (!SUI::BeginTable("WidgetPath", Columns, Height, false))
    {
        return;
    }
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
}

void SUIInspectorPanel::DrawFacts(const FUIWidgetRecord& Widget)
{
    // A label column and a value column: the box and padding with the colors of their marks on
    // the screen, the state as chips, the line of code that drew it
    static constexpr FUIColumn Columns[] = {{.Label = "Fact", .Width = 88.0f}, {.Label = "Value"}};
    if (!SUI::BeginTable("Facts", Columns, 0.0f, false))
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

    const FStringView PaddingToken = FUIInspector::FindPaddingToken(Widget);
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

    SUI::TableRow();
    SUI::TableColumn();
    SUI::Text("Code", EUITone::Muted);
    SUI::TableColumn();
    const FStringView File = FUIInspector::GetShortFile(Widget.Site.File);
    const int32 Slash = File.FindLast("/");
    SUI::TextInFont(FString::Format("{}:{}", Slash == IndexNone ? File : File.RightChop(Slash + 1), Widget.Site.Line), EUIFont::MonoSmall);
    SUI::Tooltip(FString::Format("{}:{}", File, Widget.Site.Line));
    SUI::EndTable();
}
