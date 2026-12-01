#pragma once

#include "CoreMinimal.h"
#include "AgentPanel/Data/FAgentData.h"

// The Agent Session's library: whether an AI agent is connected to the editor, and what it may do
// without asking (Ask every time, Ask for deletes, Allow all). Agents reach the editor through the
// session mode of <Project>CLI; until it exists, none connects, and the permission still applies
// to the first one that will
class FAgentSession final
{
public: // Functions
    FAgentSession() = delete;

    /** The permissions, as the setting writes them and as people read them, in the same order */
    static constexpr FStringView PolicyIds[] = {"ask", "destructive", "all"};
    static constexpr FStringView PolicyLabels[] = {"Ask Every Time", "Ask for Deletes", "Allow All"};

    /** Registers the permission setting into Data */
    static void Start(FAgentData& Data, class MEditor& Editor);

    /** Removes the permission setting */
    static void Stop(class MEditor& Editor);

    /** True while an agent is connected; never, until the session mode exists */
    [[nodiscard]] static bool IsConnected() { return false; }

    /** The chip for the menu bar: "Agent · off" or "Agent · idle" */
    [[nodiscard]] static FStringView GetChipText() { return IsConnected() ? FStringView("Agent \xC2\xB7 idle") : FStringView("Agent \xC2\xB7 off"); }

    /** The index of the permission in PolicyIds */
    [[nodiscard]] static int32 GetPolicy(const FAgentData& Data);

    /** Sets the permission to PolicyIds[Index], kept between runs */
    static void SetPolicy(class MEditor& Editor, int32 Index);
};
