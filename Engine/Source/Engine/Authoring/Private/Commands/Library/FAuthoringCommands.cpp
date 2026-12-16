#include "Commands/Library/FAuthoringCommands.h"

#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FPrefabCommands.h"
#include "Commands/Library/FWorldCommands.h"
#include "SceneEditing/Library/FSceneCommands.h"

void FAuthoringCommands::RegisterAll(MCommands& Commands, const FAuthoringCommandContext& Context)
{
    FSceneCommands::Register(Commands,
        {
            .GetScene = Context.GetScene,
            .Assets = Context.Assets,
            .GetDocuments = Context.GetDocuments,
            .CanEdit = Context.CanEdit,
            .OnSceneAdded = Context.OnFilesChanged,
            .OpenPrefab = Context.OpenPrefab,
        });
    FWorldCommands::Register(Commands,
        {
            .Types = Context.Types,
            .Prefabs = Context.Prefabs,
            .Meshes = Context.Meshes,
            .CanEdit = Context.CanEdit,
            .GetSelection = Context.GetSelection,
            .GetSelectedEntities = Context.GetSelectedEntities,
            .Select = Context.Select,
            .SelectMany = Context.SelectMany,
            .GetNewLocation = Context.GetNewLocation,
            .GetClipboard = Context.GetClipboard,
            .SetClipboard = Context.SetClipboard,
        });
    FAssetCommands::Register(Commands, MakeAssetContext(Context));
    FPrefabCommands::Register(Commands,
        {
            .Prefabs = Context.Prefabs,
            .Assets = Context.Assets,
            .Types = Context.Types,
            .CanEdit = Context.CanEdit,
            .OnChanged = Context.OnFilesChanged,
            .Select = Context.Select,
            .GetNewLocation = Context.GetNewLocation,
            .GetDocuments = Context.GetDocuments,
        });
}

FAssetCommandContext FAuthoringCommands::MakeAssetContext(const FAuthoringCommandContext& Context)
{
    return {
        .Assets = Context.Assets,
        .Scene = Context.GetScene ? &Context.GetScene() : nullptr,
        .Types = Context.Types,
        .ProjectFile = Context.ProjectFile,
        .CanEdit = Context.CanEdit,
        .OnChanged = Context.OnFilesChanged,
        .GetDocuments = Context.GetDocuments,
    };
}
