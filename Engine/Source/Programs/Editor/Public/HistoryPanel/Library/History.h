#pragma once

#include "CoreMinimal.h"
#include "HistoryPanel/Data/HistoryData.h"

// The History panel's library: which transactions show their commands, and undo and redo
//
// Owner of:   nothing; the state is FHistoryData, which the caller keeps
// Writes:     the FHistoryData passed in; the edit world through the undo and redo commands
// Reads:      the editor's transactions and commands
// Events:     none
// Uses:       the editor
// Saved:      nothing
class FHistory final
{
public: // Functions
    FHistory() = delete;

    /** The transactions, the newest first, as the panel shows them */
    [[nodiscard]] static TArray<FHistoryRowView> GetRows(const FHistoryData& Data, class MEditor& Editor);

    /** What the panel says when there is no transaction, or empty when there are some */
    [[nodiscard]] static FStringView GetEmptyMessage(class MEditor& Editor);

    /** True when the transaction made at Time shows its commands */
    [[nodiscard]] static bool IsExpanded(const FHistoryData& Data, double Time) { return Data.Expanded.Contains(Time); }

    /** Shows the commands of the transaction made at Time, or hides them */
    static void ToggleExpanded(FHistoryData& Data, double Time);

    /** True when there is a change to take back, or to make again */
    [[nodiscard]] static bool CanUndo(class MEditor& Editor);
    [[nodiscard]] static bool CanRedo(class MEditor& Editor);

    /** Takes back the last change, or makes the change that was undone again, through the commands */
    static void Undo(class MEditor& Editor);
    static void Redo(class MEditor& Editor);
};
