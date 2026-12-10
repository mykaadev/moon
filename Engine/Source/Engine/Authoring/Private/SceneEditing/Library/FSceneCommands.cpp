#include "SceneEditing/Library/FSceneCommands.h"

#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FPrefabCommands.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "SceneEditing/MSceneDocument.h"

void FSceneCommands::Register(MCommands& Commands, const FSceneCommandContext& Context)
{
    const FCommandInput Discard{
        .Name = "discard", .Type = "bool", .Description = "Leave the document even with unsaved changes"};
    Commands.Register({.Id = "scene.new",
        .Title = "New Scene",
        .Category = "Scene",
        .Description = "Starts an empty scene without a file. The undo history starts again.",
        .Shortcut = "Ctrl N",
        .Inputs = {Discard},
        .CanRun = Context.CanEdit,
        .Run = MCommands::Bind(&New, Context)});
    Commands.Register({.Id = "scene.open",
        .Title = "Open Scene",
        .Category = "Scene",
        .Description = "Loads a scene into the edit world, in place of the open one. The undo history starts again.",
        .Shortcut = "Ctrl O",
        .Inputs = {{.Name = "scene",
                       .Type = "asset",
                       .bRequired = true,
                       .Description = "The scene's name, its path in Content such as Scenes/Arena, or its id"},
            Discard},
        .CanRun = Context.CanEdit,
        .Run = MCommands::Bind(&Open, Context)});
    Commands.Register({.Id = "scene.saveAs",
        .Title = "Save Scene as",
        .Category = "Scene",
        .Description = "Gives the scene a file, Scenes/Name/Name.scene, and writes every object.",
        .Inputs = {{.Name = "name",
            .Type = "text",
            .bRequired = true,
            .Description = "Letters, digits, _ and -, starting with a letter"}},
        .CanRun = Context.CanEdit,
        .Run = MCommands::Bind(&SaveAs, Context)});
    Commands.Register({.Id = "prefab.edit",
        .Title = "Edit Prefab",
        .Category = "Prefab",
        .Description = "Opens a prefab to change it with the same commands as a scene. Saving it updates every "
                       "instance that did not change a value itself.",
        .Inputs = {{.Name = "prefab",
                       .Type = "asset",
                       .bRequired = true,
                       .Description = "The prefab's name, its path in Content such as Prefabs/Ship, or its id"},
            Discard},
        .CanRun = Context.CanEdit,
        .Run = MCommands::Bind(&EditPrefab, Context)});
    Commands.Register({.Id = "file.saveAll",
        .Title = "Save All",
        .Category = "File",
        .Description = "Writes the objects that changed in every open scene and prefab, and removes the files of the "
                       "deleted ones. The scene's prefab instances take a saved prefab's new values where they did "
                       "not change them.",
        .Shortcut = "Ctrl S",
        .Run = MCommands::Bind(&SaveAll, Context)});
}

TResult<FString> FSceneCommands::FindFolder(FStringView Text, EAssetType Kind, const FSceneCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return FString(Text);
    }
    const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Text, Kind);
    ENGINE_RETURN_IF_ERROR(Entry);
    return FPath::GetDirectory(Context.Assets->GetContentPath(*Entry));
}

TResult<FCommandResult> FSceneCommands::New(const MCommandArguments& Arguments, const FSceneCommandContext& Context)
{
    MSceneDocument& Scene = Context.GetScene();
    ENGINE_RETURN_IF_ERROR(CheckDiscard(Scene, Arguments));
    Scene.New();
    return FCommandResult{.Message = "Started a new scene."};
}

TResult<FCommandResult> FSceneCommands::Open(const MCommandArguments& Arguments, const FSceneCommandContext& Context)
{
    MSceneDocument& Scene = Context.GetScene();
    ENGINE_RETURN_IF_ERROR(CheckDiscard(Scene, Arguments));
    const TResult<FString> Folder = FindFolder(*Arguments.Find("scene"), EAssetType::Scene, Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    const TResult<int32> Opened = Scene.Open(*Folder);
    ENGINE_RETURN_IF_ERROR(Opened);
    return FCommandResult{.Message = FString::Format("Opened {} ({} entities).", Scene.GetName(), *Opened)};
}

TResult<FCommandResult> FSceneCommands::SaveAs(const MCommandArguments& Arguments, const FSceneCommandContext& Context)
{
    MSceneDocument& Scene = Context.GetScene();
    if (Scene.IsPrefab())
    {
        return MakeError("{} is a prefab, which keeps its file: save it with file.saveAll.", Scene.GetName());
    }
    const TResult<int32> Written = Scene.SaveAs(*Arguments.Find("name"));
    ENGINE_RETURN_IF_ERROR(Written);
    if (Context.OnSceneAdded)
    {
        Context.OnSceneAdded();
    }
    return FCommandResult{
        .Message = FString::Format("Saved {} as {} ({} objects).", Scene.GetName(), Scene.GetReference(), *Written)};
}

TResult<FCommandResult> FSceneCommands::EditPrefab(
    const MCommandArguments& Arguments, const FSceneCommandContext& Context)
{
    const TResult<FString> Folder = FindFolder(*Arguments.Find("prefab"), EAssetType::Prefab, Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    const FString& Reference = *Folder;
    MSceneDocument& Scene = Context.GetScene();
    if (!FFileSystem::IsFile(MSceneDocument::GetPrefabFile(Scene.GetContentDirectory(), Reference)))
    {
        return MakeError("'{}' is not a prefab: give the prefab's name, such as Ship.", Reference);
    }

    // A tool may open it beside the scene; otherwise it takes the scene document's place
    if (!Context.OpenPrefab)
    {
        ENGINE_RETURN_IF_ERROR(CheckDiscard(Scene, Arguments));
    }
    const TResult<int32> Opened = Context.OpenPrefab ? Context.OpenPrefab(Reference) : Scene.Open(Reference);
    ENGINE_RETURN_IF_ERROR(Opened);
    const FString Name = Context.OpenPrefab
        ? FPath::GetBaseFileName(MSceneDocument::GetPrefabFile(Scene.GetContentDirectory(), Reference))
        : Scene.GetName();
    return FCommandResult{.Message = FString::Format("Editing the prefab {} ({} entities).", Name, *Opened)};
}

TResult<FCommandResult> FSceneCommands::SaveAll(const MCommandArguments&, const FSceneCommandContext& Context)
{
    MSceneDocument& Scene = Context.GetScene();
    const TArray<MSceneDocument*> Documents =
        Context.GetDocuments ? Context.GetDocuments() : TArray<MSceneDocument*>{&Scene};
    int32 Written = 0;
    TArray<FString> Names;
    for (MSceneDocument* const Document : Documents)
    {
        if (Document->IsUntitled() && Document != &Scene)
        {
            continue;
        }
        const TResult<int32> Saved = Save(*Document, Scene);
        ENGINE_RETURN_IF_ERROR(Saved);
        if (*Saved > 0)
        {
            Names.Add(Document->GetName());
        }
        Written += *Saved;
    }
    if (Written == 0 && Documents.Num() == 1)
    {
        return FCommandResult{.Message = FString::Format("{} has nothing to save.", Scene.GetName())};
    }
    if (Written == 0)
    {
        return FCommandResult{.Message = "Nothing to save."};
    }
    const FStringView FileNoun = Written == 1 ? "file" : "files";
    return FCommandResult{
        .Message = FString::Format("Saved {} ({} {}).", FString::Join(Names, ", "), Written, FileNoun)};
}

TResult<int32> FSceneCommands::Save(MSceneDocument& Document, MSceneDocument& Scene)
{
    if (!Document.IsPrefab() || &Document == &Scene || Scene.GetPrefabs() == nullptr)
    {
        return Document.Save();
    }
    return FPrefabCommands::FollowPrefabs(Scene.GetWorld(), Scene.GetTypes(), *Scene.GetPrefabs(),
        [&Document]()
    {
        return Document.Save();
    });
}

TResult<void> FSceneCommands::CheckDiscard(MSceneDocument& Document, const MCommandArguments& Arguments)
{
    const FString* const Discard = Arguments.Find("discard");
    const int32 Unsaved = Document.GetUnsavedCount();
    if (Unsaved > 0 && (Discard == nullptr || *Discard != "true"))
    {
        return MakeError("{} has {} unsaved {}: save with file.saveAll, or add --discard.", Document.GetName(), Unsaved,
            Unsaved == 1 ? "object" : "objects");
    }
    return {};
}
