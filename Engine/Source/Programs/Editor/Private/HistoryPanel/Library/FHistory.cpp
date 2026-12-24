#include "HistoryPanel/Library/FHistory.h"

#include "Common/Library/FEditorText.h"
#include "MEditor.h"
#include "Transactions/MTransactions.h"

void FHistory::ToggleExpanded(FHistoryData& Data, double Time)
{
    if (Data.Expanded.Remove(Time) == 0)
    {
        Data.Expanded.Add(Time);
    }
}

bool FHistory::CanUndo(MEditor& Editor)
{
    return Editor.GetCommands().CanRun("edit.undo");
}

bool FHistory::CanRedo(MEditor& Editor)
{
    return Editor.GetCommands().CanRun("edit.redo");
}

void FHistory::Undo(MEditor& Editor)
{
    Editor.RunCommand("edit.undo");
}

void FHistory::Redo(MEditor& Editor)
{
    Editor.RunCommand("edit.redo");
}

TArray<FHistoryRowView> FHistory::GetRows(const FHistoryData& Data, MEditor& Editor)
{
    // The newest first; the line sits between the undone transactions and the done ones
    const MTransactions& Transactions = Editor.GetTransactions();
    const int32 Done = Transactions.GetDoneCount();
    TArray<FHistoryRowView> Rows;
    for (int32 Index = Transactions.Num() - 1; Index >= 0; --Index)
    {
        const FTransactionInfo& Info = Transactions.GetInfo(Index);
        FHistoryRowView Row;
        Row.Time = Info.Time;
        Row.Title = Info.Title;
        switch (Info.Source)
        {
        case EChangeSource::Editor:
            Row.Source = "You";
            Row.SourceTone = EUITone::Accent;
            break;
        case EChangeSource::Console:
            Row.Source = "Console";
            Row.SourceTone = EUITone::Code;
            break;
        case EChangeSource::Tool:
            Row.Source = "Script";
            Row.SourceTone = EUITone::Code;
            break;
        case EChangeSource::Assistant:
            Row.Source = "AI";
            Row.SourceTone = EUITone::Special;
            break;
        }
        Row.Detail = FString::Format("{} \xC2\xB7 {}", FString::FormatCount(Info.Commands.Num(), "command", "commands"),
            FEditorText::FormatAge(Info.Time));
        Row.bUndone = Index >= Done;
        Row.bExpanded = Data.Expanded.Contains(Info.Time);
        Row.Commands = Info.Commands;
        Row.bHereBelow = Index == Done && Done < Transactions.Num();
        Rows.Add(MoveTemp(Row));
    }
    return Rows;
}

FStringView FHistory::GetEmptyMessage(MEditor& Editor)
{
    if (Editor.GetTransactions().Num() > 0)
    {
        return {};
    }
    return Editor.IsPlaying() ? FStringView("The play world keeps no history. Stop offers to keep the values you change by hand.")
                              : FStringView("Changes to the edit world appear here, and can be undone.");
}
