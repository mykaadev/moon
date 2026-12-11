#pragma once

#include "CoreMinimal.h"
#include "HistoryPanel/Data/FHistoryData.h"
#include "Panels/UI/SEditorPanel.h"

// The History panel (Scene.History): the edit world's transactions, the newest first; a click
// shows a transaction's commands, and undone ones are faded above a line that marks where the
// world is now
class SHistoryPanel final : public SEditorPanel
{
public: // Functions
    /** A History panel for InEditor */
    explicit SHistoryPanel(class MEditor& InEditor);

private:
    //~ Begin SEditorPanel
    [[nodiscard]] TArray<FUIPanelDesc> MakeTabs() override;
    //~ End SEditorPanel

    /** Draws the panel */
    void Draw();

    /** Draws the transaction Info, Row rows from the top; true when it was clicked */
    [[nodiscard]] bool DrawRow(const FHistoryRowView& Info, int32 Row);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The panel's state */
    FHistoryData Data;
};
