#include "HistoryPanel/UI/SHistoryPanel.h"

#include "HistoryPanel/Library/FHistory.h"

#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "Panels/FEditorPanels.h"
#include "Profiling/Library/FTrace.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUILongList.h"

SHistoryPanel::SHistoryPanel(MEditor& InEditor)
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

void SHistoryPanel::Draw()
{
    // The header: what the list is, then Undo and Redo
    SUI::TextInFont("Transactions \xC2\xB7 newest first", EUIFont::Small, EUITone::Faint);
    const float UndoWidth = SUI::GetButtonWidth("Undo", EUIIcon::Undo);
    const float RedoWidth = SUI::GetButtonWidth("Redo", EUIIcon::Redo);
    SUI::SameLine();
    SUI::AlignRight(UndoWidth + RedoWidth + SUI::GetItemSpacing().X);
    {
        const SUIDisabledScope Disabled(!FHistory::CanUndo(Editor));
        if (SUI::Button("Undo", EUIButton::Outline, EUIIcon::Undo))
        {
            FHistory::Undo(Editor);
        }
    }
    SUI::Tooltip("Take back the last change (Ctrl Z)");
    SUI::SameLine();
    {
        const SUIDisabledScope Disabled(!FHistory::CanRedo(Editor));
        if (SUI::Button("Redo", EUIButton::Outline, EUIIcon::Redo))
        {
            FHistory::Redo(Editor);
        }
    }
    SUI::Tooltip("Make the change that was undone again (Ctrl Y)");
    SUI::Space(4.0f);

    if (const FStringView Empty = FHistory::GetEmptyMessage(Editor); !Empty.IsEmpty())
    {
        SUI::TextWrapped(Empty, EUITone::Faint);
        return;
    }

    // The rows, and the line that marks where the world is now
    const TArray<FHistoryRowView> Rows = FHistory::GetRows(Data, Editor);
    for (int32 Row = 0; Row < Rows.Num(); ++Row)
    {
        if (DrawRow(Rows[Row], Row))
        {
            FHistory::ToggleExpanded(Data, Rows[Row].Time);
        }
        if (Rows[Row].bHereBelow)
        {
            const FUIColors& Colors = SUI::GetStyle().Colors;
            const SUIFontScope Font(EUIFont::Small);
            const FStringView Label = "you are here \xC2\xB7 above can be redone";
            const SUICanvas Canvas(FString::Format("History.Here.{}", Row), FVector2(SUI::GetAvailableSize().X, SUI::Scaled(16.0f)));
            const FVector2 Size = Canvas.GetSize();
            const float LabelWidth = SUI::MeasureText(Label, EUIFont::Small);
            const float LineEnd = Size.X - LabelWidth - SUI::Scaled(18.0f);
            Canvas.Line(FVector2(SUI::Scaled(4.0f), Size.Y * 0.5f), FVector2(LineEnd, Size.Y * 0.5f), Colors.Accent);
            Canvas.Text(FVector2(LineEnd + SUI::Scaled(8.0f), (Size.Y - SUI::GetLineHeight(EUIFont::Small)) * 0.5f), Label, Colors.Accent);
        }
    }
}

bool SHistoryPanel::DrawRow(const FHistoryRowView& Info, int32 Row)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const bool bUndone = Info.bUndone;
    const bool bExpanded = Info.bExpanded;

    // One line: who, what, how many commands and when; undone ones are faded and struck through
    const float Height = SUI::Scaled(22.0f);
    const SUICanvas Canvas(FString::Format("History.{}", Row), FVector2(SUI::GetAvailableSize().X, Height));
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Canvas.IsHovered() ? Colors.Hover : (Row % 2 == 1 ? Colors.RowAlt : Colors.Panel));
    const uint8 Alpha = bUndone ? 115 : 255;
    const float Padding = SUI::Scaled(10.0f);
    const float Gap = SUI::Scaled(8.0f);

    const FUIChipColors ChipColors = FUIStyles::GetChipColors(SUI::GetStyle(), Info.SourceTone);
    const FStringView Source = Info.Source;
    float X = Padding;
    {
        const SUIFontScope Font(EUIFont::Small);
        const float ChipWidth = SUI::MeasureText(Source, EUIFont::Small) + SUI::Scaled(12.0f);
        const float ChipHeight = SUI::GetLineHeight(EUIFont::Small) + SUI::Scaled(2.0f);
        const float ChipTop = (Size.Y - ChipHeight) * 0.5f;
        Canvas.FillRect(FVector2(X, ChipTop), FVector2(X + ChipWidth, ChipTop + ChipHeight),
            ChipColors.Background.WithAlpha(Alpha), SUI::Scaled(3.0f));
        Canvas.Text(FVector2(X + SUI::Scaled(6.0f), ChipTop + SUI::Scaled(1.0f)), Source,
            ChipColors.Text.WithAlpha(Alpha));
        X += ChipWidth + Gap;
    }

    const FString& Detail = Info.Detail;
    float DetailWidth = 0.0f;
    {
        const SUIFontScope Font(EUIFont::Small);
        DetailWidth = SUI::MeasureText(Detail, EUIFont::Small);
        Canvas.Text(FVector2(Size.X - Padding - DetailWidth, (Size.Y - SUI::GetLineHeight(EUIFont::Small)) * 0.5f), Detail,
            Colors.TextFaint.WithAlpha(Alpha));
    }
    const float TitleTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
    Canvas.TextInBox(FVector2(X, TitleTop),
        FVector2(Size.X - Padding - DetailWidth - Gap, TitleTop + SUI::GetLineHeight(EUIFont::Text)), Info.Title,
        Colors.Text.WithAlpha(Alpha));
    if (bUndone)
    {
        const float TitleWidth = FMath::Min(SUI::MeasureText(Info.Title), Size.X - Padding - DetailWidth - Gap - X);
        Canvas.Line(FVector2(X, Size.Y * 0.5f), FVector2(X + TitleWidth, Size.Y * 0.5f), Colors.Text.WithAlpha(Alpha));
    }
    const bool bClicked = Canvas.WasClicked();
    SUI::Tooltip(bExpanded ? "Hide the commands" : "Show the commands");

    // The commands, under the title
    if (bExpanded)
    {
        SUI::Indent(60.0f);
        const float LineHeight = SUI::GetLineHeight(EUIFont::MonoSmall);
        for (const FString& Command : Info.Commands)
        {
            // A command with several lines is as tall as its text, so it is always drawn
            if (!Command.Contains("\n") && SUILongList::SkipRow(LineHeight))
            {
                continue;
            }
            SUI::TextInFont(Command, EUIFont::MonoSmall, EUITone::Muted);
        }
        if (Info.Commands.IsEmpty())
        {
            SUI::TextInFont("No command line: a direct edit.", EUIFont::Small, EUITone::Faint);
        }
        SUI::Unindent(60.0f);
        SUI::Space(2.0f);
    }
    return bClicked;
}
