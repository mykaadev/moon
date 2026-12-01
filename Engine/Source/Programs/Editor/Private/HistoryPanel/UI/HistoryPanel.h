#pragma once

#include "CoreMinimal.h"
#include "HistoryPanel/Data/HistoryData.h"

// The History panel (Scene.History): the edit world's transactions, the newest first, with
// who made each one, how many commands it ran and when. A click shows its commands. The
// transactions that were undone are faded and struck through above a line that marks where
// the world is now; Undo and Redo move that line
//
// It only draws; its state is FHistoryData, read and changed through the FHistory library
//
// Owner of:   the panel's state (through the library only)
// Writes:     Start, Stop
// Reads:      nothing
// Events:     none
// Uses:       the editor's transactions and commands, the UI layer
// Saved:      nothing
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

    /** Draws the transaction at Index, Row rows from the top; true when it was clicked */
    [[nodiscard]] bool DrawRow(int32 Index, int32 Row, bool bUndone);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The panel's state, which only the FHistory library reads and writes */
    FHistoryData Data;
};
