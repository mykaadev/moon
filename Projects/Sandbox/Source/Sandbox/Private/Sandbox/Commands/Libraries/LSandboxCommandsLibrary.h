#pragma once

#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"

// The Sandbox's own editor commands, which also put items in the editor's menus
class LSandboxCommandsLibrary final
{
public: // Functions
    LSandboxCommandsLibrary() = delete;

    /** Adds the commands to Commands */
    static void Register(class MCommandRegistry& Commands);
};
