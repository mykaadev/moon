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
};
