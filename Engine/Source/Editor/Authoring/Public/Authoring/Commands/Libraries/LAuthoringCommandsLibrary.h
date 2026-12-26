#pragma once

#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"

// Every authoring command at once, wired the same way for each tool
class LAuthoringCommandsLibrary final
{
public: // Functions
    LAuthoringCommandsLibrary() = delete;

    /** Registers the scene, world, asset and prefab commands in Commands */
    static void RegisterAll(MCommandRegistry& Commands, const FAuthoringCommandContext& Context);

    /** Lets Command run only while CanEdit of Context allows */
    static void RunOnlyInEditing(FCommandDesc& Command, const FAuthoringCommandContext& Context);

    /** Registers Command as an undoable world edit that runs only while CanEdit allows */
    static void RegisterEdit(MCommandRegistry& Commands, FCommandDesc Command, const FAuthoringCommandContext& Context,
        TFunction<TResult<FCommandResult>(const FCommandArguments&)> Run);
};
