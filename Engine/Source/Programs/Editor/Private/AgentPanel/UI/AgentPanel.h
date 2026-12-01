#pragma once

#include "CoreMinimal.h"
#include "AgentPanel/Data/AgentData.h"

// The Agent Session panel (Tools.Agent): whether an AI agent is connected to the editor,
// what it may do without asking (Ask every time, Ask for deletes, Allow all), a request that
// waits for approval, and the agent's latest reads and play controls. It only draws; the
// session and the permission are the FAgentSession library's, over FAgentData
//
// Owner of:   the panel's state (through the library only)
// Writes:     Start, Stop
// Reads:      nothing
// Events:     none
// Uses:       the editor, the settings, the UI layer
// Saved:      editor.AgentPolicy in the user's settings
class SAgentPanel final
{
public: // Functions
    /** The panel of InEditor */
    explicit SAgentPanel(class MEditor& InEditor);

    /** Registers the panel and the permission setting */
    void Start();

    /** Removes them */
    void Stop();

private:
    /** Draws the panel */
    void Draw();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The panel's state, which only the FAgentSession library reads and writes */
    FAgentData Data;
};
