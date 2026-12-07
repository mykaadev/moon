#include "CommandsPanel/Library/FRecentCommands.h"

#include "Application/MApplication.h"
#include "Common/Library/FEditorText.h"
#include "HistoryPanel/Library/FHistory.h"
#include "MEditor.h"
#include "UI/MUIContext.h"

int32 FRecentCommands::CountNew(const FCommandsData& Data, MEditor& Editor)
{
    return FMath::Max(Editor.GetCommands().GetRecentRuns().Num() - Data.SeenRuns, 0);
}

void FRecentCommands::MarkSeen(FCommandsData& Data, MEditor& Editor)
{
    Data.SeenRuns = Editor.GetCommands().GetRecentRuns().Num();
}

TArray<FCommandRunView> FRecentCommands::GetRuns(MEditor& Editor)
{
    const TArray<FCommandRecord>& Runs = Editor.GetCommands().GetRecentRuns();
    TArray<FCommandRunView> Views;
    for (int32 Index = Runs.Num() - 1; Index >= 0; --Index)
    {
        const FCommandRecord& Run = Runs[Index];
        const bool bConsole = Run.Source == EChangeSource::Console;
        Views.Add({
            .Age = FEditorText::FormatAge(Run.Time),
            .Who = bConsole ? FStringView("Console") : FStringView("You"),
            .WhoTone = bConsole ? EUITone::Prefab : EUITone::Accent,
            .Line = Run.Line,
            .Result = Run.Result,
            .ResultTone = Run.bSucceeded ? EUITone::Muted : EUITone::Error,
        });
    }
    return Views;
}

void FRecentCommands::ShowHistory(MEditor& Editor)
{
    Editor.GetApplication().GetUI().FocusPanel(FHistory::PanelId);
}
