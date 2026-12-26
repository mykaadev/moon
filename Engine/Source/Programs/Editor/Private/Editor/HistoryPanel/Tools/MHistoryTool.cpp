#include "Editor/HistoryPanel/Tools/MHistoryTool.h"

#include "Editor/HistoryPanel/Libraries/LHistoryLibrary.h"

#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "UI/Widgets/WUILongListWidget.h"

MHistoryTool::MHistoryTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FUIPanelDesc HistoryPanel(FEditorPanels::History, "History");
    HistoryPanel.OldIds = {"Level.History"};
    HistoryPanel.Group = FUIPanelGroups::Scene;
    HistoryPanel.bMainSection = true;
    HistoryPanel.bListed = false;
    HistoryPanel.Icon = EUIIcon::History;
    HistoryPanel.DefaultDock = EUIDock::RightBottom;
    HistoryPanel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(HistoryPanel));
}

void MHistoryTool::Draw()
{
    // The header: what the list is, then Undo and Redo
    LUILibrary::TextInFont("Transactions \xC2\xB7 newest first", EUIFont::Small, EUITone::Faint);
    const float UndoWidth = LUILibrary::GetButtonWidth("Undo", EUIIcon::Undo);
    const float RedoWidth = LUILibrary::GetButtonWidth("Redo", EUIIcon::Redo);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(UndoWidth + RedoWidth + LUILibrary::GetItemSpacing().X);
    {
        const MUIDisabledScope Disabled(!LHistoryLibrary::CanUndo(Editor));
        if (LUILibrary::Button("Undo", EUIButton::Outline, EUIIcon::Undo))
        {
            LHistoryLibrary::Undo(Editor);
        }
    }
    LUILibrary::Tooltip("Take back the last change (Ctrl Z)");
    LUILibrary::SameLine();
    {
        const MUIDisabledScope Disabled(!LHistoryLibrary::CanRedo(Editor));
        if (LUILibrary::Button("Redo", EUIButton::Outline, EUIIcon::Redo))
        {
            LHistoryLibrary::Redo(Editor);
        }
    }
    LUILibrary::Tooltip("Make the change that was undone again (Ctrl Y)");
    LUILibrary::Space(4.0f);

    if (const FStringView Empty = LHistoryLibrary::GetEmptyMessage(Editor); !Empty.IsEmpty())
    {
        LUILibrary::TextWrapped(Empty, EUITone::Faint);
        return;
    }

    // The rows, and the line that marks where the world is now
    const TArray<FHistoryRowView> Rows = LHistoryLibrary::GetRows(Data, Editor);
    for (int32 Row = 0; Row < Rows.Num(); ++Row)
    {
        if (DrawRow(Rows[Row], Row))
        {
            LHistoryLibrary::ToggleExpanded(Data, Rows[Row].Time);
        }
        if (Rows[Row].bHereBelow)
        {
            const FUIColors& Colors = LUILibrary::GetStyle().Colors;
            const MUIFontScope Font(EUIFont::Small);
            const FStringView Label = "you are here \xC2\xB7 above can be redone";
            const WUICanvasWidget Canvas(FString::Format("History.Here.{}", Row), FVector2(LUILibrary::GetAvailableSize().X, LUILibrary::Scaled(16.0f)));
            const FVector2 Size = Canvas.GetSize();
            const float LabelWidth = LUILibrary::MeasureText(Label, EUIFont::Small);
            const float LineEnd = Size.X - LabelWidth - LUILibrary::Scaled(18.0f);
            Canvas.Line(FVector2(LUILibrary::Scaled(4.0f), Size.Y * 0.5f), FVector2(LineEnd, Size.Y * 0.5f), Colors.Accent);
            Canvas.Text(FVector2(LineEnd + LUILibrary::Scaled(8.0f), (Size.Y - LUILibrary::GetLineHeight(EUIFont::Small)) * 0.5f), Label, Colors.Accent);
        }
    }
}

bool MHistoryTool::DrawRow(const FHistoryRowView& Info, int32 Row)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const bool bUndone = Info.bUndone;
    const bool bExpanded = Info.bExpanded;

    // One line: who, what, how many commands and when; undone ones are faded and struck through
    const float Height = LUILibrary::Scaled(22.0f);
    const WUICanvasWidget Canvas(FString::Format("History.{}", Row), FVector2(LUILibrary::GetAvailableSize().X, Height));
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Canvas.IsHovered() ? Colors.Hover : (Row % 2 == 1 ? Colors.RowAlt : Colors.Panel));
    const uint8 Alpha = bUndone ? 115 : 255;
    const float Padding = LUILibrary::Scaled(10.0f);
    const float Gap = LUILibrary::Scaled(8.0f);

    const FUIChipColors ChipColors = LUIStylesLibrary::GetChipColors(LUILibrary::GetStyle(), Info.SourceTone);
    const FStringView Source = Info.Source;
    float X = Padding;
    {
        const MUIFontScope Font(EUIFont::Small);
        const float ChipWidth = LUILibrary::MeasureText(Source, EUIFont::Small) + LUILibrary::Scaled(12.0f);
        const float ChipHeight = LUILibrary::GetLineHeight(EUIFont::Small) + LUILibrary::Scaled(2.0f);
        const float ChipTop = (Size.Y - ChipHeight) * 0.5f;
        Canvas.FillRect(FVector2(X, ChipTop), FVector2(X + ChipWidth, ChipTop + ChipHeight),
            ChipColors.Background.WithAlpha(Alpha), LUILibrary::Scaled(3.0f));
        Canvas.Text(FVector2(X + LUILibrary::Scaled(6.0f), ChipTop + LUILibrary::Scaled(1.0f)), Source,
            ChipColors.Text.WithAlpha(Alpha));
        X += ChipWidth + Gap;
    }

    const FString& Detail = Info.Detail;
    float DetailWidth = 0.0f;
    {
        const MUIFontScope Font(EUIFont::Small);
        DetailWidth = LUILibrary::MeasureText(Detail, EUIFont::Small);
        Canvas.Text(FVector2(Size.X - Padding - DetailWidth, (Size.Y - LUILibrary::GetLineHeight(EUIFont::Small)) * 0.5f), Detail,
            Colors.TextFaint.WithAlpha(Alpha));
    }
    const float TitleTop = (Size.Y - LUILibrary::GetLineHeight(EUIFont::Text)) * 0.5f;
    Canvas.TextInBox(FVector2(X, TitleTop),
        FVector2(Size.X - Padding - DetailWidth - Gap, TitleTop + LUILibrary::GetLineHeight(EUIFont::Text)), Info.Title,
        Colors.Text.WithAlpha(Alpha));
    if (bUndone)
    {
        const float TitleWidth = LMathLibrary::Min(LUILibrary::MeasureText(Info.Title), Size.X - Padding - DetailWidth - Gap - X);
        Canvas.Line(FVector2(X, Size.Y * 0.5f), FVector2(X + TitleWidth, Size.Y * 0.5f), Colors.Text.WithAlpha(Alpha));
    }
    const bool bClicked = Canvas.WasClicked();
    LUILibrary::Tooltip(bExpanded ? "Hide the commands" : "Show the commands");

    // The commands, under the title
    if (bExpanded)
    {
        LUILibrary::Indent(60.0f);
        const float LineHeight = LUILibrary::GetLineHeight(EUIFont::MonoSmall);
        for (const FString& Command : Info.Commands)
        {
            // A command with several lines is as tall as its text, so it is always drawn
            if (!Command.Contains("\n") && WUILongListWidget::SkipRow(LineHeight))
            {
                continue;
            }
            LUILibrary::TextInFont(Command, EUIFont::MonoSmall, EUITone::Muted);
        }
        if (Info.Commands.IsEmpty())
        {
            LUILibrary::TextInFont("No command line: a direct edit.", EUIFont::Small, EUITone::Faint);
        }
        LUILibrary::Unindent(60.0f);
        LUILibrary::Space(2.0f);
    }
    return bClicked;
}
