#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"

// Every authoring command at once: the scene, world, asset and prefab commands, wired the same way for each tool
//
//     FAuthoringCommandContext Context;
//     Context.GetScene = GetOpenScene;
//     Context.Assets = &Registry;
//     Context.Types = &Types;
//     FAuthoringCommands::RegisterAll(Commands, Context);
class FAuthoringCommands final
{
public: // Functions
    FAuthoringCommands() = delete;

    /** Registers the scene, world, asset and prefab commands in Commands, working on what Context gives */
    static void RegisterAll(MCommands& Commands, const FAuthoringCommandContext& Context);

    /** Registers Command in Commands as an edit of the world that does Run: it lands in the undo history, and runs only
     *  while Context's CanEdit lets it */
    static void RegisterEdit(MCommands& Commands, FCommandDesc Command, const FAuthoringCommandContext& Context,
        TFunction<TResult<FCommandResult>(const MCommandArguments&)> Run);
};
