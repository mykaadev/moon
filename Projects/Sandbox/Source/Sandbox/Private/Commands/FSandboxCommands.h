#pragma once

#include "Commands/CommandsTypes.h"
#include "CoreMinimal.h"

// The Sandbox's own editor commands, which also put items in the editor's menus: they test the
// menus that modules extend
//
//     sandbox.describe --entity=Rock
//     sandbox.count
class FSandboxCommands final
{
public: // Functions
    FSandboxCommands() = delete;

    /** Adds the commands to Commands */
    static void Register(class MCommands& Commands);

private: // Functions
    /** Says what the entity --entity holds: its children, its behaviors and where it is */
    [[nodiscard]] static TResult<FCommandResult> Describe(class MCommands& Commands, const class MCommandArguments& Arguments);

    /** Counts the entities of the open scene */
    [[nodiscard]] static TResult<FCommandResult> Count(class MCommands& Commands);
};
