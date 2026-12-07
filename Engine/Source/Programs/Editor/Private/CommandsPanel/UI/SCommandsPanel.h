#pragma once

#include "CommandsPanel/Data/FCommandsData.h"
#include "CoreMinimal.h"

// The Commands panel (Agent.Commands): the latest commands, the newest first, with when they ran,
// who ran them, the line and what it did. Its tab counts the commands that ran since it last showed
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

    /** The panel's state */
    FCommandsData Data;
};
