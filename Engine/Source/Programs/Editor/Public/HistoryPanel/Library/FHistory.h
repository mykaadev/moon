#pragma once

#include "CoreMinimal.h"
#include "HistoryPanel/Data/FHistoryData.h"
#include "Panels/FEditorPanels.h"

// The History panel's logic: which transactions show their commands, and undo and redo
class FHistory final
{
public: // Functions
    FHistory() = delete;

    /** The id of the History panel */
    static constexpr FStringView PanelId = FEditorPanels::History.GetText();

    /** The transactions, the newest first, as the panel shows them */
    [[nodiscard]] static TArray<FHistoryRowView> GetRows(const FHistoryData& Data, class MEditor& Editor);

    /** What the panel says when there is no transaction, or empty when there are some */
    [[nodiscard]] static FStringView GetEmptyMessage(class MEditor& Editor);

    /** True when the transaction made at Time shows its commands */
    [[nodiscard]] static bool IsExpanded(const FHistoryData& Data, double Time) { return Data.Expanded.Contains(Time); }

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
};
