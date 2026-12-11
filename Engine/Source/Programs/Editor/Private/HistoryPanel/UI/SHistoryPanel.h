#pragma once

#include "CoreMinimal.h"
#include "HistoryPanel/Data/FHistoryData.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"

// The History panel (Scene.History): the edit world's transactions, the newest first; a click
// shows a transaction's commands, and undone ones are faded above a line that marks where the
// world is now
class SHistoryPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::History;

    /** A History panel for InEditor */
    explicit SHistoryPanel(class MEditor& InEditor);

private:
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
