#pragma once

#include "CoreMinimal.h"

// The Agent Session panel (Tools.Agent): whether an AI agent is connected to the editor
class SAgentPanel final
{
public: // Functions
    /** The panel of InEditor */
    explicit SAgentPanel(class MEditor& InEditor);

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
};
