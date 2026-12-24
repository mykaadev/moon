#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"

// Every authoring command at once, wired the same way for each tool
class FAuthoringCommands final
{
public: // Functions
    FAuthoringCommands() = delete;

    /** Registers the scene, world, asset and prefab commands in Commands */
    static void RegisterAll(MCommands& Commands, const FAuthoringCommandContext& Context);

    /** Lets Command run only while CanEdit of Context allows */
    static void RunOnlyInEditing(FCommandDesc& Command, const FAuthoringCommandContext& Context);

    /** Registers Command as an undoable world edit that runs only while CanEdit allows */
    static void RegisterEdit(MCommands& Commands, FCommandDesc Command, const FAuthoringCommandContext& Context,
        TFunction<TResult<FCommandResult>(const MCommandArguments&)> Run);
};
