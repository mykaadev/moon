#pragma once

#include "CoreMinimal.h"
#include "Settings/Settings.h"

// The Agent Session panel (Tools.Agent): whether an AI agent is connected to the editor,
// what it may do without asking (Ask every time, Ask for deletes, Allow all), a request that
// waits for approval, and the agent's latest reads and play controls. Agents reach the
// editor through the session mode of <Project>CLI; until it exists, the panel says that no
// agent can connect, and the permission still applies to the first one that will
//
// Owner of:   nothing; the permission is a user setting
// Writes:     Start, Stop
// Reads:      GetPolicy, IsConnected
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

    /** True while an agent is connected; never, until the session mode exists */
    [[nodiscard]] static bool IsConnected() { return false; }

    /** The chip for the menu bar: "Agent · off" or "Agent · idle" */
    [[nodiscard]] static FStringView GetChipText() { return IsConnected() ? FStringView("Agent \xC2\xB7 idle") : FStringView("Agent \xC2\xB7 off"); }

private:
    /** Draws the panel */
    void Draw();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What an agent may do without asking: ask, destructive or all */
    TSetting<FString> Policy;
};
