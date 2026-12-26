#include "Editor/HistoryPanel/Libraries/LHistoryLibrary.h"

#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Editor/Common/Libraries/LEditorTextLibrary.h"
#include "Editor/Objects/MEditor.h"

void LHistoryLibrary::ToggleExpanded(FHistoryData& Data, double Time)
{
    if (Data.Expanded.Remove(Time) == 0)
    {
        Data.Expanded.Add(Time);
    }
}

bool LHistoryLibrary::CanUndo(MEditor& Editor)
{
    return Editor.GetCommands().CanRun("edit.undo");
}

bool LHistoryLibrary::CanRedo(MEditor& Editor)
{
    return Editor.GetCommands().CanRun("edit.redo");
}

void LHistoryLibrary::Undo(MEditor& Editor)
{
    Editor.RunCommand("edit.undo");
}

void LHistoryLibrary::Redo(MEditor& Editor)
{
    Editor.RunCommand("edit.redo");
}

TArray<FHistoryRowView> LHistoryLibrary::GetRows(const FHistoryData& Data, MEditor& Editor)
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
            LEditorTextLibrary::FormatAge(Info.Time));
        Row.bUndone = Index >= Done;
        Row.bExpanded = Data.Expanded.Contains(Info.Time);
        Row.Commands = Info.Commands;
        Row.bHereBelow = Index == Done && Done < Transactions.Num();
        Rows.Add(MoveTemp(Row));
    }
    return Rows;
}

FStringView LHistoryLibrary::GetEmptyMessage(MEditor& Editor)
{
    if (Editor.GetTransactions().Num() > 0)
    {
        return {};
    }
    return Editor.IsPlaying() ? FStringView("The play world keeps no history. Stop offers to keep the values you change by hand.")
                              : FStringView("Changes to the edit world appear here, and can be undone.");
}
