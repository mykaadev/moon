#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"

#include "Authoring/Assets/Libraries/LDataTablesLibrary.h"
#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LAssetValueCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LPrefabCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/Graphs/Libraries/LGraphCommandsLibrary.h"
#include "Authoring/Packing/Libraries/LGamePacksLibrary.h"
#include "Authoring/SceneEditing/Libraries/LSceneCommandsLibrary.h"

void LAuthoringCommandsLibrary::RegisterAll(MCommandRegistry& Commands, const FAuthoringCommandContext& Context)
{
    LSceneCommandsLibrary::Register(Commands, Context);
    LWorldCommandsLibrary::Register(Commands, Context);
    LAssetCommandsLibrary::Register(Commands, Context);
    LGamePacksLibrary::Register(Commands, Context);
    LAssetValueCommandsLibrary::Register(Commands, Context);
    LDataTablesLibrary::Register(Commands, Context);
    LGraphCommandsLibrary::Register(Commands, Context);
    LPrefabCommandsLibrary::Register(Commands, Context);
}

void LAuthoringCommandsLibrary::RunOnlyInEditing(FCommandDesc& Command, const FAuthoringCommandContext& Context)
{
    Command.CanRun = Context.CanEdit;
    Command.RunsWhen = "while the game is stopped";
}

void LAuthoringCommandsLibrary::RegisterEdit(MCommandRegistry& Commands, FCommandDesc Command,
    const FAuthoringCommandContext& Context, TFunction<TResult<FCommandResult>(const FCommandArguments&)> Run)
{
    Command.bUndoable = true;
    RunOnlyInEditing(Command, Context);
    Command.Run = MoveTemp(Run);
    Commands.Register(MoveTemp(Command));
}
