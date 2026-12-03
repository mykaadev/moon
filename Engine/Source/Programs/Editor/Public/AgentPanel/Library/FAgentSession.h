#pragma once

#include "CoreMinimal.h"

// Whether an AI agent is connected to the editor. Agents reach the editor through the session
// mode of <Project>CLI; until it exists, none connects
class FAgentSession final
{
public: // Functions
    FAgentSession() = delete;

    /** True while an agent is connected; never, until the session mode exists */
    [[nodiscard]] static bool IsConnected() { return false; }

    /** The chip for the menu bar: "Agent · off" or "Agent · idle" */
    [[nodiscard]] static FStringView GetChipText() { return IsConnected() ? FStringView("Agent \xC2\xB7 idle") : FStringView("Agent \xC2\xB7 off"); }
};
