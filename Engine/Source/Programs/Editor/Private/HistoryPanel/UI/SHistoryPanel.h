#pragma once

#include "CoreMinimal.h"
#include "HistoryPanel/Data/FHistoryData.h"

// The History panel (Scene.History): the edit world's transactions, the newest first; a click
// shows a transaction's commands, and undone ones are faded above a line that marks where the
// world is now
class SHistoryPanel final
{
public: // Functions
    /** A History panel for InEditor */
    explicit SHistoryPanel(class MEditor& InEditor);

    /** Registers the panel */
    void Start();

    /** Removes the panel */
    void Stop();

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
