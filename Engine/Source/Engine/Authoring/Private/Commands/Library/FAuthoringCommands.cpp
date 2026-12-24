#include "Commands/Library/FAuthoringCommands.h"

#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FAssetValueCommands.h"
#include "Commands/Library/FPrefabCommands.h"
#include "Commands/Library/FWorldCommands.h"
#include "Graphs/Library/FGraphCommands.h"
#include "SceneEditing/Library/FSceneCommands.h"

void FAuthoringCommands::RegisterAll(MCommands& Commands, const FAuthoringCommandContext& Context)
{
    FSceneCommands::Register(Commands, Context);
    FWorldCommands::Register(Commands, Context);
    FAssetCommands::Register(Commands, Context);
    FAssetValueCommands::Register(Commands, Context);
    FGraphCommands::Register(Commands, Context);
    FPrefabCommands::Register(Commands, Context);
}

void FAuthoringCommands::RunOnlyInEditing(FCommandDesc& Command, const FAuthoringCommandContext& Context)
{
    Command.CanRun = Context.CanEdit;
    Command.RunsWhen = "while the game is stopped";
}

void FAuthoringCommands::RegisterEdit(MCommands& Commands, FCommandDesc Command,
    const FAuthoringCommandContext& Context, TFunction<TResult<FCommandResult>(const MCommandArguments&)> Run)
{
    Command.bUndoable = true;
    RunOnlyInEditing(Command, Context);
    Command.Run = MoveTemp(Run);
    Commands.Register(MoveTemp(Command));
}
