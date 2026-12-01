#pragma once

#include "CoreMinimal.h"
#include "CommandsPanel/Data/CommandsData.h"

// The Commands panel (Agent.Commands): the latest commands, the newest first, with when they ran,
// who ran them, the line and what it did, and the way to the full History. Its tab counts the
// commands that ran since it last showed
//
// It only draws; its state is FCommandsData, read and changed through the FRecentCommands library
//
// Owner of:   the panel's state (through the library only)
// Writes:     Start, Stop
// Reads:      nothing
// Events:     none
// Uses:       the editor's commands, the UI layer
// Saved:      nothing
class SCommandsPanel final
{
public: // Functions
    /** A Commands panel for InEditor */
    explicit SCommandsPanel(class MEditor& InEditor);

    /** Registers the panel */
    void Start();

    /** Removes the panel */
    void Stop();

private:
    /** Draws the panel */
    void Draw();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The panel's state, which only the FRecentCommands library reads and writes */
    FCommandsData Data;
};
