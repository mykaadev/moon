#pragma once

#include "Core/CoreMinimal.h"

// The commands that find and run what a project registers in its console, for programs that only know the editor's commands
class LConsoleLinesLibrary final
{
public: // Functions
    LConsoleLinesLibrary() = delete;

    /** Adds console.find and console.run to Commands */
    static void RegisterCommands(class MEditor& Editor, class MCommandRegistry& Commands);

private: // Functions
    /** The console's commands that are not the editor's own and have Search in their name or their description */
    [[nodiscard]] static TResult<struct FCommandResult> Find(class MEditor& Editor, FStringView Search);
};
