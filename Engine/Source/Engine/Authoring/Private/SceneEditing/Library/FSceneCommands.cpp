#include "SceneEditing/Library/FSceneCommands.h"

#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FPrefabCommands.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "SceneEditing/MSceneDocument.h"
#include "World/FWorldAssetTypes.h"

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
    FCommandInput Force;
    Force.Name = "force";
    Force.Type = "bool";
    Force.Description = "Write the objects changed here over files that another program changed";
    Commands.Register({.Id = "file.saveAll",
        .Title = "Save All",
        .Category = "File",
        .Description = "Writes the objects that changed in every open scene and prefab, and removes the files of the "
                       "deleted ones. The prefab's instances in the other ones take its new values where they did not "
                       "change them. Fails, and writes nothing, when another program changed the files of a document "
                       "with unsaved changes since it was opened or saved.",
        .Shortcut = "Ctrl S",
        .Inputs = {Force},
        .Run = MCommands::Bind(&SaveAll, Context)});
}

TResult<FString> FSceneCommands::FindFile(FStringView Text, FName Type, const FSceneCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("Scenes and prefabs cannot be found here: there is no asset registry.");
    }
    const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Text, Type);
    ENGINE_RETURN_IF_ERROR(Entry);
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
    return Entry->SourcePath;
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
    const TResult<FString> File = FindFile(*Arguments.FindArgument("scene"), FWorldAssetTypes::Scene, Context);
    ENGINE_RETURN_IF_ERROR(File);
    const TResult<int32> Opened = Scene.Open(*File);
    ENGINE_RETURN_IF_ERROR(Opened);
    return FCommandResult{.Message = FString::Format("Opened the scene {} ({} entities).", Scene.GetName(), *Opened)};
}

TResult<FCommandResult> FSceneCommands::SaveAs(const MCommandArguments& Arguments, const FSceneCommandContext& Context)
{
    MSceneDocument& Scene = Context.GetScene();
    if (Scene.IsPrefab())
    {
        return MakeError("{} is a prefab, which keeps its file: save it with file.saveAll.", Scene.GetName());
    }
    const TResult<int32> Written = Scene.SaveAs(*Arguments.FindArgument("name"));
    ENGINE_RETURN_IF_ERROR(Written);
    if (Context.OnSceneAdded)
    {
        Context.OnSceneAdded();
        Scene.ReadAssetId();
    }
    return FCommandResult{
        .Message = FString::Format("Saved {} as Content/{} ({} objects).", Scene.GetName(), Scene.GetReference(), *Written)};
}

TResult<FCommandResult> FSceneCommands::EditPrefab(
    const MCommandArguments& Arguments, const FSceneCommandContext& Context)
{
    const TResult<FString> File = FindFile(*Arguments.FindArgument("prefab"), FWorldAssetTypes::Prefab, Context);
    ENGINE_RETURN_IF_ERROR(File);
    MSceneDocument& Scene = Context.GetScene();

    // A tool may open it beside the scene; otherwise it takes the scene document's place
    if (!Context.OpenPrefab)
    {
        ENGINE_RETURN_IF_ERROR(CheckDiscard(Scene, Arguments));
    }
    const TResult<int32> Opened = Context.OpenPrefab ? Context.OpenPrefab(*File) : Scene.Open(*File);
    ENGINE_RETURN_IF_ERROR(Opened);
    return FCommandResult{
        .Message = FString::Format("Editing the prefab {} ({} entities).", FPath::GetBaseFileName(*File), *Opened)};
}

TResult<FCommandResult> FSceneCommands::SaveAll(const MCommandArguments& Arguments, const FSceneCommandContext& Context)
{
    MSceneDocument& Scene = Context.GetScene();
    const TArray<MSceneDocument*> Documents =
        Context.GetDocuments ? Context.GetDocuments() : TArray<MSceneDocument*>{&Scene};
    const FString* const Force = Arguments.FindArgument("force");
    const bool bForce = Force != nullptr && *Force == "true";

    // Every document is checked before the first is written, so a refused save writes nothing
    for (int32 Index = 0; Index < Documents.Num() && Documents.Num() > 1 && !bForce; ++Index)
    {
        ENGINE_RETURN_IF_ERROR(Documents[Index]->CheckConflicts());
    }
    int32 Written = 0;
    TArray<FString> Names;
    for (MSceneDocument* const Document : Documents)
    {
        if (Document->IsUntitled() && Document != &Scene)
        {
            continue;
        }
        const TResult<int32> Saved = Save(*Document, Documents, bForce);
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

TResult<int32> FSceneCommands::Save(MSceneDocument& Document, const TArray<MSceneDocument*>& Documents, bool bForce)
{
    TArray<MWorld*> Others;
    for (const MSceneDocument* const Other : Documents)
    {
        if (Other != &Document)
        {
            Others.Add(&Other->GetWorld());
        }
    }
    if (!Document.IsPrefab() || Others.IsEmpty() || Document.GetPrefabs() == nullptr)
    {
        return Document.Save(bForce);
    }
    return FPrefabCommands::FollowPrefabs(Others, Document.GetTypes(), *Document.GetPrefabs(),
        [&Document, bForce]()
    {
        return Document.Save(bForce);
    });
}

TResult<void> FSceneCommands::CheckDiscard(MSceneDocument& Document, const MCommandArguments& Arguments)
{
    const FString* const Discard = Arguments.FindArgument("discard");
    const int32 Unsaved = Document.GetUnsavedCount();
    if (Unsaved > 0 && (Discard == nullptr || *Discard != "true"))
    {
        return MakeError("{} has {} unsaved {}: save with file.saveAll, or add --discard.", Document.GetName(), Unsaved,
            Unsaved == 1 ? "object" : "objects");
    }
    return {};
}
