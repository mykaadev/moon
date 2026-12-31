#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/HistoryPanel/Types/FHistoryData.h"

// The logic of the History panel, which shows the history of the tab in front: which transactions show their commands, and undo and redo
class LHistoryLibrary final
{
public: // Functions
    LHistoryLibrary() = delete;

    /** The transactions, the newest first, as the panel shows them */
    [[nodiscard]] static TArray<FHistoryRowView> GetRows(const FHistoryData& Data, class MEditor& Editor);

    /** What the panel says when there is no transaction, or empty when there are some */
    [[nodiscard]] static FStringView GetEmptyMessage(class MEditor& Editor);

    /** Shows the commands of the transaction made at Time, or hides them */
    static void ToggleExpanded(FHistoryData& Data, double Time);

    /** True when there is a change to take back */
    [[nodiscard]] static bool CanUndo(class MEditor& Editor);

    /** True when there is an undone change to make again */
    [[nodiscard]] static bool CanRedo(class MEditor& Editor);

    /** Takes back the last change, through the commands */
    static void Undo(class MEditor& Editor);

    /** Makes the change that was undone last again, through the commands */
    static void Redo(class MEditor& Editor);

    /** Undoes or redoes, so that the transaction made at Time is the last one that counts */
    static void GoTo(class MEditor& Editor, double Time);
};
