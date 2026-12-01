#include "HistoryPanel.h"

#include "Application/Application.h"
#include "Editor.h"
#include "Profiling/Trace.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"
#include "UI/UIContext.h"

// The id of the History panel
static constexpr FStringView HistoryPanelId = "Scene.History";

SHistoryPanel::SHistoryPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SHistoryPanel::Start()
{
    Editor.GetApplication().GetUI().GetPanels().Register({
        .Id = FString(HistoryPanelId),
        .OldIds = {"Level.History"},
        .Title = "History",
        .Group = "Scene",
        .Icon = EUIIcon::History,
        .DefaultDock = EUIDock::RightBottom,
        .Draw = [this]()
        {
            Draw();
        },
    });
}

void SHistoryPanel::Stop()
{
    Editor.GetApplication().GetUI().GetPanels().Unregister(HistoryPanelId);
}

void SHistoryPanel::Draw()
{
    const MTransactions& Transactions = Editor.GetTransactions();

    // The header: what the list is, then Undo and Redo
    SUI::TextInFont("Transactions \xC2\xB7 newest first", EUIFont::Small, EUITone::Faint);
    const float UndoWidth = SUI::GetButtonWidth("Undo", EUIIcon::Undo);
    const float RedoWidth = SUI::GetButtonWidth("Redo", EUIIcon::Redo);
    SUI::SameLine();
    SUI::AlignRight(UndoWidth + RedoWidth + SUI::GetItemSpacing().X);
    {
        const SUIDisabledScope Disabled(!Editor.GetCommands().CanRun("edit.undo"));
        if (SUI::Button("Undo", EUIButton::Outline, EUIIcon::Undo))
        {
            Editor.RunCommand("edit.undo");
        }
    }
    SUI::Tooltip("Take back the last change (Ctrl Z)");
    SUI::SameLine();
    {
        const SUIDisabledScope Disabled(!Editor.GetCommands().CanRun("edit.redo"));
        if (SUI::Button("Redo", EUIButton::Outline, EUIIcon::Redo))
        {
            Editor.RunCommand("edit.redo");
        }
    }
    SUI::Tooltip("Make the change that was undone again (Ctrl Y)");
    SUI::Space(4.0f);

    if (Transactions.Num() == 0)
    {
        SUI::TextWrapped(Editor.IsPlaying() ? "The play world keeps no history; Stop throws its changes away." : "Changes to the edit world appear here, and can be undone.", EUITone::Faint);
        return;
    }

    // The newest first; the line sits between the undone transactions and the done ones
    const int32 Done = Transactions.GetDoneCount();
    int32 Row = 0;
    for (int32 Index = Transactions.Num() - 1; Index >= 0; --Index, ++Row)
    {
        const double Time = Transactions.GetInfo(Index).Time;
        if (DrawRow(Index, Row, Index >= Done))
        {
            const int32 Found = Expanded.Find(Time);
            if (Found >= 0)
            {
                Expanded.RemoveAt(Found);
            }
            else
            {
                Expanded.Add(Time);
            }
        }
        if (Index == Done && Done < Transactions.Num())
        {
            const FUIColors& Colors = SUI::GetStyle().Colors;
            const SUIFontScope Font(EUIFont::Small);
            const FStringView Label = "you are here \xC2\xB7 above can be redone";
            const SUICanvas Canvas(FString::Format("History.Here.{}", Index), {SUI::GetAvailableSize().X, SUI::Scaled(16.0f)});
            const FVector2 Size = Canvas.GetSize();
            const float LabelWidth = SUI::MeasureText(Label, EUIFont::Small);
            const float LineEnd = Size.X - LabelWidth - SUI::Scaled(18.0f);
            Canvas.Line({SUI::Scaled(4.0f), Size.Y * 0.5f}, {LineEnd, Size.Y * 0.5f}, Colors.Accent);
            Canvas.Text({LineEnd + SUI::Scaled(8.0f), (Size.Y - SUI::GetLineHeight(EUIFont::Small)) * 0.5f}, Label, Colors.Accent);
        }
    }
}

bool SHistoryPanel::DrawRow(int32 Index, int32 Row, bool bUndone)
{
    const FTransactionInfo& Info = Editor.GetTransactions().GetInfo(Index);
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const bool bExpanded = Expanded.Contains(Info.Time);

    // One line: who, what, how many commands and when; undone ones are faded and struck through
    const float Height = SUI::Scaled(22.0f);
    const SUICanvas Canvas(FString::Format("History.{}", Index), {SUI::GetAvailableSize().X, Height});
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect({0.0f, 0.0f}, Size, Canvas.IsHovered() ? Colors.Hover : (Row % 2 == 1 ? Colors.RowAlt : Colors.Panel));
    const uint8 Alpha = bUndone ? 115 : 255;
    const float Padding = SUI::Scaled(10.0f);
    const float Gap = SUI::Scaled(8.0f);

    const bool bConsole = Info.Source == EChangeSource::Console;
    const FStringView Source = bConsole ? FStringView("Console") : FStringView("You");
    float X = Padding;
    {
        const SUIFontScope Font(EUIFont::Small);
        const float ChipWidth = SUI::MeasureText(Source, EUIFont::Small) + SUI::Scaled(12.0f);
        const float ChipHeight = SUI::GetLineHeight(EUIFont::Small) + SUI::Scaled(2.0f);
        const float ChipTop = (Size.Y - ChipHeight) * 0.5f;
        Canvas.FillRect({X, ChipTop}, {X + ChipWidth, ChipTop + ChipHeight}, (bConsole ? Colors.ChipPrefab : Colors.ChipAccent).WithAlpha(Alpha), SUI::Scaled(3.0f));
        Canvas.Text({X + SUI::Scaled(6.0f), ChipTop + SUI::Scaled(1.0f)}, Source, (bConsole ? Colors.ChipPrefabText : Colors.ChipAccentText).WithAlpha(Alpha));
        X += ChipWidth + Gap;
    }

    const FString Detail = FString::Format("{} {} \xC2\xB7 {}", Info.Commands.Num(), Info.Commands.Num() == 1 ? "command" : "commands", FormatAge(Info.Time));
    float DetailWidth = 0.0f;
    {
        const SUIFontScope Font(EUIFont::Small);
        DetailWidth = SUI::MeasureText(Detail, EUIFont::Small);
        Canvas.Text({Size.X - Padding - DetailWidth, (Size.Y - SUI::GetLineHeight(EUIFont::Small)) * 0.5f}, Detail, Colors.TextFaint.WithAlpha(Alpha));
    }
    const float TitleTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
    Canvas.TextInBox({X, TitleTop}, {Size.X - Padding - DetailWidth - Gap, TitleTop + SUI::GetLineHeight(EUIFont::Text)}, Info.Title, Colors.Text.WithAlpha(Alpha));
    if (bUndone)
    {
        const float TitleWidth = FMath::Min(SUI::MeasureText(Info.Title), Size.X - Padding - DetailWidth - Gap - X);
        Canvas.Line({X, Size.Y * 0.5f}, {X + TitleWidth, Size.Y * 0.5f}, Colors.Text.WithAlpha(Alpha));
    }
    const bool bClicked = Canvas.WasClicked();
    SUI::Tooltip(bExpanded ? "Hide the commands" : "Show the commands");

    // The commands, under the title
    if (bExpanded)
    {
        SUI::Indent(60.0f);
        for (const FString& Command : Info.Commands)
        {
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

FString SHistoryPanel::FormatAge(double Time)
{
    const double Seconds = static_cast<double>(FTrace::Now()) * 1.0e-9 - Time;
    if (Seconds < 60.0)
    {
        return FString("now");
    }
    if (Seconds < 3600.0)
    {
        return FString::Format("{} min", static_cast<int32>(Seconds / 60.0));
    }
    return FString::Format("{} h", static_cast<int32>(Seconds / 3600.0));
}
