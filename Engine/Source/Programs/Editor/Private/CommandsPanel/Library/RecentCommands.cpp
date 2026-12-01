#include "CommandsPanel/Library/RecentCommands.h"

#include "Editor.h"

int32 FRecentCommands::CountNew(const FCommandsData& Data, MEditor& Editor)
{
    return FMath::Max(Editor.GetCommands().GetRecentRuns().Num() - Data.SeenRuns, 0);
}

void FRecentCommands::MarkSeen(FCommandsData& Data, MEditor& Editor)
{
    Data.SeenRuns = Editor.GetCommands().GetRecentRuns().Num();
}
