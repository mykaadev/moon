#include "Authoring/SceneEditing/Libraries/LSceneCommandsLibrary.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LPrefabCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Libraries/LSceneProblemsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Types/FWorldAssetTypes.h"

void LSceneCommandsLibrary::Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context)
{
    const FCommandInput Discard =
        FCommandInput::MakeOptional("discard", "bool", "Leave the document even with unsaved changes");

    FCommandDesc New("scene.new", "New Scene");
    New.Category = "Scene";
    New.Description = "Starts an empty scene. Undo history is cleared.";
    New.Shortcut = "Ctrl N";
    New.Inputs = {Discard};
    LAuthoringCommandsLibrary::RunOnlyInEditing(New, Context);
    New.Run = MCommandRegistry::Bind(&LSceneCommandsLibrary::New, Context);
    Commands.Register(MoveTemp(New));

    FCommandDesc Open("scene.open", "Open Scene\xE2\x80\xA6");
    Open.Category = "Scene";
    Open.Description = "Replaces the open scene. Undo history is cleared.";
    Open.Shortcut = "Ctrl O";
    Open.Inputs = {
        FCommandInput::MakeRequired("scene", "asset",
            "The scene's name, its path in Content such as Scenes/Arena, or its id"),
        Discard,
    };
    LAuthoringCommandsLibrary::RunOnlyInEditing(Open, Context);
    Open.Run = MCommandRegistry::Bind(&LSceneCommandsLibrary::Open, Context);
    Commands.Register(MoveTemp(Open));

    FCommandDesc SaveAs("scene.saveAs", "Save Scene As\xE2\x80\xA6");
    SaveAs.Category = "Scene";
    SaveAs.Description = "Gives the scene a file, Scenes/Name.asset, and writes every object.";
    SaveAs.Inputs = {FCommandInput::MakeRequired("name", "text", "Letters, digits, _ and -, starting with a letter")};
    LAuthoringCommandsLibrary::RunOnlyInEditing(SaveAs, Context);
    SaveAs.Run = MCommandRegistry::Bind(&LSceneCommandsLibrary::SaveAs, Context);
    Commands.Register(MoveTemp(SaveAs));

    FCommandDesc EditPrefab("prefab.edit", "Edit Prefab");
    EditPrefab.Category = "Prefab";
    EditPrefab.Description = "Opens a prefab to change it with the same commands as a scene. Saving it updates every "
        "instance that did not change a value itself.";
    EditPrefab.Inputs = {
        FCommandInput::MakeRequired("prefab", "asset",
            "The prefab's name, its path in Content such as Prefabs/Ship, or its id"),
        Discard,
    };
    LAuthoringCommandsLibrary::RunOnlyInEditing(EditPrefab, Context);
    EditPrefab.Run = MCommandRegistry::Bind(&LSceneCommandsLibrary::EditPrefab, Context);
    Commands.Register(MoveTemp(EditPrefab));

    FCommandDesc SaveAll("file.saveAll", "Save All");
    SaveAll.Category = "File";
    SaveAll.Description = "Writes the objects that changed in every open scene and prefab, and removes the files of "
        "the deleted ones. The prefab's instances in the other ones take its new values where they did not change "
        "them. Fails, and writes nothing, when another program changed the files of a document with unsaved changes "
        "since it was opened or saved.";
    SaveAll.Shortcut = "Ctrl S";
    SaveAll.Inputs = {FCommandInput::MakeOptional(
        "force", "bool", "Write the objects changed here over files that another program changed")};
    SaveAll.Run = MCommandRegistry::Bind(&LSceneCommandsLibrary::SaveAll, Context);
    Commands.Register(MoveTemp(SaveAll));

    FCommandDesc Problems("scene.problems", "List Problems");
    Problems.Category = "Scene";
    Problems.Description = "Lists what is wrong in the scene or prefab in front, such as an asset that is gone, and the command that "
        "fixes it.";
    Problems.bReadsOnly = true;
    Problems.bAnswersList = true;
    Problems.Run = [&Commands, Context](const FCommandArguments&)
    {
        return ListProblems(MTransactions::FromCommands(Commands).GetWorld(), Context);
    };
    Commands.Register(MoveTemp(Problems));
}

TResult<FCommandResult> LSceneCommandsLibrary::ListProblems(MWorld& World, const FAuthoringCommandContext& Context)
{
    FCommandResult Result("The scene has no problems.");
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"Entity", "Path", "Problem", "Fix"};
    for (const FSceneProblem& Problem : LSceneProblemsLibrary::Find(World, *Context.Types, *Context.Assets))
    {
        Table.Rows.Add({LWorldCommandsLibrary::GetReference(Problem.Entity), Problem.Path, Problem.Message, Problem.FixLine});
    }
    return Result;
}

TResult<FString> LSceneCommandsLibrary::FindFile(FStringView Text, FName Type, const FAuthoringCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("Scenes and prefabs cannot be found here: there is no asset registry.");
    }
    const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Text, Type);
    ENGINE_RETURN_IF_ERROR(Entry);
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
    return Entry->File;
}

TResult<FCommandResult> LSceneCommandsLibrary::New(
    const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    MSceneDocument& Scene = Context.GetScene();
    ENGINE_RETURN_IF_ERROR(CheckDiscard(Scene, Arguments));
    Scene.New();
    if (Context.OnSceneOpened)
    {
        Context.OnSceneOpened();
    }
    return FCommandResult("Started a new scene.");
}

TResult<FCommandResult> LSceneCommandsLibrary::Open(
    const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    MSceneDocument& Scene = Context.GetScene();
    ENGINE_RETURN_IF_ERROR(CheckDiscard(Scene, Arguments));
    const TResult<FString> File = FindFile(Arguments.GetArgument("scene"), FWorldAssetTypes::Scene, Context);
    ENGINE_RETURN_IF_ERROR(File);
    const TResult<int32> Opened = Scene.Open(*File);
    ENGINE_RETURN_IF_ERROR(Opened);
    if (Context.OnSceneOpened)
    {
        Context.OnSceneOpened();
    }
    return FCommandResult(FString::Format("Opened the scene {} ({} entities).", Scene.GetName(), *Opened));
}

TResult<FCommandResult> LSceneCommandsLibrary::SaveAs(
    const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    MSceneDocument& Scene = Context.GetScene();
    if (Scene.IsPrefab())
    {
        return MakeError("{} is a prefab, which keeps its file: save it with file.saveAll.", Scene.GetName());
    }
    const TResult<int32> Written = Scene.SaveAs(Arguments.GetArgument("name"));
    ENGINE_RETURN_IF_ERROR(Written);
    if (Context.OnFilesChanged)
    {
        Context.OnFilesChanged();
        Scene.ReadAssetId();
    }
    return FCommandResult(
        FString::Format("Saved {} as Content/{} ({} objects).", Scene.GetName(), Scene.GetReference(), *Written));
}

TResult<FCommandResult> LSceneCommandsLibrary::EditPrefab(
    const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FString> File = FindFile(Arguments.GetArgument("prefab"), FWorldAssetTypes::Prefab, Context);
    ENGINE_RETURN_IF_ERROR(File);
    MSceneDocument& Scene = Context.GetScene();

    // A tool may open it beside the scene; otherwise it takes the scene document's place
    if (!Context.OpenPrefab)
    {
        ENGINE_RETURN_IF_ERROR(CheckDiscard(Scene, Arguments));
    }
    const TResult<int32> Opened = Context.OpenPrefab ? Context.OpenPrefab(*File) : Scene.Open(*File);
    ENGINE_RETURN_IF_ERROR(Opened);
    return FCommandResult(
        FString::Format("Editing the prefab {} ({} entities).", LPathLibrary::GetBaseFileName(*File), *Opened));
}

TResult<FCommandResult> LSceneCommandsLibrary::SaveAll(
    const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    MSceneDocument& Scene = Context.GetScene();
    const TArray<MSceneDocument*> Documents =
        Context.GetDocuments ? Context.GetDocuments() : TArray<MSceneDocument*>{&Scene};
    const bool bForce = Arguments.IsOn("force");

    // Every document is checked before the first is written, so a refused save writes nothing
    TArray<MSceneDocument*> Checked;
    for (MSceneDocument* const Document : Documents)
    {
        if (!bForce && Document->GetUnsavedCount() > 0)
        {
            ENGINE_RETURN_IF_ERROR(Document->CheckConflicts());
            Checked.Add(Document);
        }
    }
    int32 Written = 0;
    TArray<FString> Names;
    for (MSceneDocument* const Document : Documents)
    {
        if (Document->IsUntitled() && Document != &Scene)
        {
            continue;
        }

        // One without changes may get some as it follows a prefab saved before it, and is checked then
        const TResult<int32> Saved = Save(*Document, Documents, bForce, Checked.Contains(Document));
        ENGINE_RETURN_IF_ERROR(Saved);
        if (*Saved > 0)
        {
            Names.Add(Document->GetName());
        }
        Written += *Saved;
    }
    if (Written == 0 && Documents.Num() == 1)
    {
        return FCommandResult(FString::Format("{} has nothing to save.", Scene.GetName()));
    }
    if (Written == 0)
    {
        return FCommandResult("Nothing to save.");
    }
    const FStringView FileNoun = Written == 1 ? "file" : "files";
    return FCommandResult(FString::Format("Saved {} ({} {}).", FString::Join(Names, ", "), Written, FileNoun));
}

TResult<int32> LSceneCommandsLibrary::Save(
    MSceneDocument& Document, const TArray<MSceneDocument*>& Documents, bool bForce, bool bChecked)
{
    const auto Write = [&Document, bForce, bChecked]()
    {
        return bChecked ? Document.SaveChecked() : Document.Save(bForce);
    };
    TArray<MWorld*> Others;
    for (const MSceneDocument* const Other : Documents)
    {
        if (Other != &Document)
        {
            Others.Add(&Other->GetWorld());
        }
    }

    // A scene that was not read has no instances
    SPrefabLibrarySubsystem* const Prefabs = Document.GetPrefabs();
    if (Others.IsEmpty() || Prefabs == nullptr || !(Document.IsPrefab() || Prefabs->HasRead(Document.GetAssetId())))
    {
        return Write();
    }
    return LPrefabCommandsLibrary::FollowPrefabs(Others, Document.GetTypes(), *Prefabs, Write);
}

TResult<void> LSceneCommandsLibrary::CheckDiscard(MSceneDocument& Document, const FCommandArguments& Arguments)
{
    const int32 Unsaved = Document.GetUnsavedCount();
    if (Unsaved > 0 && !Arguments.IsOn("discard"))
    {
        return MakeError("{} has {} unsaved {}: save with file.saveAll, or add --discard.", Document.GetName(), Unsaved,
            Unsaved == 1 ? "object" : "objects");
    }
    return {};
}
