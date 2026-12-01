#pragma once

#include "CoreMinimal.h"
#include "CommandsPanel/Data/CommandsData.h"

// The Commands panel's library: the latest command runs, and how many are new since the panel last showed
//
// Owner of:   nothing; the state is FCommandsData, which the caller keeps
// Writes:     the FCommandsData passed in
// Reads:      the editor's commands
// Events:     none
// Uses:       the editor
// Saved:      nothing
class FRecentCommands final
{
public: // Functions
    FRecentCommands() = delete;

    /** How many commands ran since the panel last showed them */
    [[nodiscard]] static int32 CountNew(const FCommandsData& Data, class MEditor& Editor);

    /** The latest runs, the newest first, as the panel shows them */
    [[nodiscard]] static TArray<FCommandRunView> GetRuns(class MEditor& Editor);

    /** Brings the History panel to the front */
    static void ShowHistory(class MEditor& Editor);

    /** Notes that the panel showed every run so far */
    static void MarkSeen(FCommandsData& Data, class MEditor& Editor);
};
