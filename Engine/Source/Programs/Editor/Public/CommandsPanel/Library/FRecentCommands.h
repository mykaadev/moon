#pragma once

#include "CommandsPanel/Data/FCommandsData.h"
#include "CoreMinimal.h"

// The latest command runs, and how many are new since the Commands panel last showed
class FRecentCommands final
{
public: // Functions
    FRecentCommands() = delete;

    /** The id of the Commands panel */
    static constexpr FStringView PanelId = "Agent.Commands";

    /** How many commands ran since the panel last showed them */
    [[nodiscard]] static int32 CountNew(const FCommandsData& Data, class MEditor& Editor);

    /** The latest runs, the newest first, as the panel shows them */
    [[nodiscard]] static TArray<FCommandRunView> GetRuns(class MEditor& Editor);

    /** Brings the History panel to the front */
    static void ShowHistory(class MEditor& Editor);

    /** Notes that the panel showed every run so far */
    static void MarkSeen(FCommandsData& Data, class MEditor& Editor);
};
