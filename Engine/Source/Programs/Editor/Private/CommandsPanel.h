#pragma once

#include "CoreMinimal.h"

// The Commands panel (Agent.Commands): the latest commands, the newest first, with when they ran,
// who ran them, the line and what it did, and the way to the full History. Its tab counts the
// commands that ran since it last showed
//
// Owner of:   how many runs the panel has shown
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

    /** How long ago Time was, such as "now", "4 min" or "2 h" */
    [[nodiscard]] static FString FormatAge(double Time);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** How many command runs the panel has shown */
    int32 SeenRuns = 0;
};
