#include "HistoryPanel/Library/History.h"

#include "Editor.h"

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
