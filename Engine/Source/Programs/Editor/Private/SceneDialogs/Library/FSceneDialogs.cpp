#include "SceneDialogs/Library/FSceneDialogs.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Console/MConsole.h"
#include "Documents/MEditorDocument.h"
#include "MEditor.h"
#include "SceneDialogs/MSceneDialogsTool.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scripts/Library/FEditorScripts.h"
#include "UI/Widgets/SUI.h"
#include "World/FWorldAssetTypes.h"

void FSceneDialogs::New(MEditor& Editor)
{
    GetData(Editor).Pending = ESceneDialogsPending::New;
    AskOrRun(Editor);
}

void FSceneDialogs::Open(MEditor& Editor, FStringView Reference)
{
    FSceneDialogsData& Data = GetData(Editor);
    Data.Pending = ESceneDialogsPending::Open;
    Data.PendingReference = FString(Reference);
    AskOrRun(Editor);
}

void FSceneDialogs::Quit(MEditor& Editor)
{
    GetData(Editor).Pending = ESceneDialogsPending::Quit;
    AskOrRun(Editor);
}

void FSceneDialogs::ShowOpen(MEditor& Editor)
{
    FSceneDialogsData& Data = GetData(Editor);
    const TArray<FSceneChoice> Scenes = GetScenes(Editor);
    Data.Chosen = Scenes.IsEmpty() ? FAssetId() : Scenes[0].Id;
    Data.OpenNext = FString(OpenDialogId);
}

void FSceneDialogs::SaveAll(MEditor& Editor)
{
    if (Editor.GetSceneDocument().IsUntitled())
    {
        ShowSaveAs(Editor);
        return;
    }

    // A command file is not there to answer, so its save fails with the reason instead
    if (!FEditorScripts::IsRunning(Editor) && FindConflicts(Editor))
    {
        GetData(Editor).OpenNext = FString(ConflictPromptId);
        return;
    }
    RunSaveAll(Editor, false);
}

void FSceneDialogs::SaveOver(MEditor& Editor)
{
    RunSaveAll(Editor, true);
}

void FSceneDialogs::TakeFromDisk(MEditor& Editor)
{
    for (MEditorDocument* const Document : Editor.GetDocuments())
    {
        MSceneDocument& File = Document->GetFile();
        if (File.GetConflicts().IsEmpty())
        {
            continue;
        }
        if (const TResult<int32> Opened = File.Open(File.GetSceneFile()); Opened.IsError())
        {
            SUI::Notify(EUINotify::Error, Opened.GetError().Message);
            Cancel(Editor);
            return;
        }
    }
    SaveAll(Editor);
}

const FUnsavedSummary& FSceneDialogs::GetConflicts(MEditor& Editor)
{
    return GetData(Editor).Conflicts;
}

void FSceneDialogs::RunSaveAll(MEditor& Editor, bool bForce)
{
    MCommandArguments Arguments;
    if (bForce)
    {
        Arguments.SetArgument("force", "true");
    }
    if (const TOptional<FCommandResult> Result = Editor.RunCommand("file.saveAll", Arguments); Result.IsSet())
    {
        SUI::Notify(EUINotify::Success, Result->Message);
        if (GetData(Editor).Pending != ESceneDialogsPending::None)
        {
            RunPending(Editor);
        }
        return;
    }
    Cancel(Editor);
}

bool FSceneDialogs::FindConflicts(MEditor& Editor)
{
    // The first six objects of each document
    FUnsavedSummary Found;
    TArray<FString> Documents;
    for (MEditorDocument* const Document : Editor.GetDocuments())
    {
        const TArray<FString> Names = Document->GetFile().GetConflicts();
        if (Names.IsEmpty())
        {
            continue;
        }
        Documents.Add(Document->GetFile().GetName());
        Found.List.Append(FString::Format("{}{}  ", Found.List.IsEmpty() ? "" : "\n", Documents.Last()));
        for (int32 Index = 0; Index < Names.Num() && Index < 6; ++Index)
        {
            Found.List.Append(FString::Format("{}{}", Index == 0 ? "" : ", ", Names[Index]));
        }
        Found.List.Append(Names.Num() > 6 ? FString::Format(" and {} more", Names.Num() - 6) : FString());
    }
    Found.Summary = FString::Format("Another program changed {} while you had unsaved changes. Save Mine writes the "
                                    "objects you changed over the files and takes the other changes. Reload from Disk "
                                    "loses your changes.",
        FString::Join(Documents, ", "));
    GetData(Editor).Conflicts = MoveTemp(Found);
    return !Documents.IsEmpty();
}

void FSceneDialogs::ShowSaveAs(MEditor& Editor)
{
    FSceneDialogsData& Data = GetData(Editor);
    Data.Name = Editor.GetSceneDocument().IsUntitled() ? FString("NewScene")
                                                       : FString::Format("{}Copy", Editor.GetSceneDocument().GetName());
    Data.OpenNext = FString(SaveAsDialogId);
}

FString FSceneDialogs::TakeDialogToOpen(MEditor& Editor)
{
    FSceneDialogsData& Data = GetData(Editor);
    FString Dialog = MoveTemp(Data.OpenNext);
    Data.OpenNext.Clear();
    return Dialog;
}

FUnsavedSummary FSceneDialogs::DescribeUnsaved(MEditor& Editor)
{
    // The scene and the names of its unsaved objects, the first six of them
    MSceneDocument& Scene = Editor.GetSceneDocument();
    const TArray<FString> Names = Scene.GetUnsavedNames();
    FUnsavedSummary Summary;
    Summary.Summary = FString::Format("{} in {} {} unsaved changes.",
        FString::FormatCount(Names.Num(), "object", "objects"), Scene.GetName(), Names.Num() == 1 ? "has" : "have");
    Summary.List = Scene.IsUntitled() ? FString("Untitled ") : FString::Format("{}  ", Scene.GetName());
    for (int32 Index = 0; Index < Names.Num() && Index < 6; ++Index)
    {
        Summary.List.Append(FString::Format("{}{}", Index == 0 ? "" : ", ", Names[Index]));
    }
    Summary.List.Append(Names.Num() > 6 ? FString::Format(" and {} more", Names.Num() - 6) : FString());
    return Summary;
}

void FSceneDialogs::Discard(MEditor& Editor)
{
    RunPending(Editor);
}

void FSceneDialogs::Cancel(MEditor& Editor)
{
    GetData(Editor).Pending = ESceneDialogsPending::None;
}

const FString& FSceneDialogs::GetName(MEditor& Editor)
{
    return GetData(Editor).Name;
}

void FSceneDialogs::SetName(MEditor& Editor, FStringView Name)
{
    GetData(Editor).Name = FString(Name);
}

FSceneNameCheck FSceneDialogs::CheckName(MEditor& Editor)
{
    const FString& Name = GetData(Editor).Name;
    const bool bValid = MSceneDocument::ValidateName(Name).IsOk();
    FSceneNameCheck Check;
    Check.bValid = bValid;
    Check.Hint = bValid ? FString::Format("Scenes/{}", Name) : FString("Letters, digits, _ and -, starting with a letter");
    Check.Tone = bValid ? EUITone::Faint : EUITone::Warning;
    return Check;
}

void FSceneDialogs::ConfirmSaveAs(MEditor& Editor)
{
    FSceneDialogsData& Data = GetData(Editor);
    if (const TOptional<FCommandResult> Result =
            Editor.RunCommand("scene.saveAs", MCommandArguments().SetArgument("name", Data.Name));
        Result.IsSet())
    {
        SUI::Notify(EUINotify::Success, Result->Message);
        if (Data.Pending != ESceneDialogsPending::None)
        {
            RunPending(Editor);
        }
        return;
    }
    Data.Pending = ESceneDialogsPending::None;
}

TArray<FSceneChoice> FSceneDialogs::GetScenes(MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetId Open = Editor.GetActiveFile().GetAssetId();
    TArray<FSceneChoice> Scenes;
    for (const FAssetEntry& Entry : Registry.GetEntries(FWorldAssetTypes::Scene))
    {
        FSceneChoice Choice;
        Choice.Id = Entry.Id;
        Choice.Name = MAssetRegistry::GetDisplayName(Entry);
        Choice.Path = Registry.GetDisplayPath(Entry);
        Choice.bOpen = Entry.Id == Open;
        Scenes.Add(MoveTemp(Choice));
    }
    Scenes.Sort([](const FSceneChoice& Left, const FSceneChoice& Right)
    {
        return Left.Path < Right.Path;
    });
    return Scenes;
}

FAssetId FSceneDialogs::GetChosen(MEditor& Editor)
{
    return GetData(Editor).Chosen;
}

void FSceneDialogs::Choose(MEditor& Editor, FAssetId Scene)
{
    GetData(Editor).Chosen = Scene;
}

void FSceneDialogs::OpenChosen(MEditor& Editor)
{
    Open(Editor, GetData(Editor).Chosen.ToString());
}

void FSceneDialogs::AskOrRun(MEditor& Editor)
{
    // Quitting loses every open document's changes; the other actions only the scene's
    int32 Unsaved = Editor.GetSceneDocument().GetUnsavedCount();
    if (GetData(Editor).Pending == ESceneDialogsPending::Quit)
    {
        Unsaved = 0;
        for (MEditorDocument* const Document : Editor.GetDocuments())
        {
            Unsaved += Document->GetFile().GetUnsavedCount();
        }
    }
    if (Unsaved > 0 && FEditorScripts::IsRunning(Editor))
    {
        // A command file is not there to answer the question, so its line fails instead
        GetData(Editor).Pending = ESceneDialogsPending::None;
        Editor.GetApplication().GetConsole().Print(
            FString::Format("{} not saved: save or revert them first.", FString::FormatCount(Unsaved, "change is", "changes are")),
            EConsoleTone::Error);
        return;
    }
    if (Unsaved > 0)
    {
        GetData(Editor).OpenNext = FString(SavePromptId);
        return;
    }
    RunPending(Editor);
}

void FSceneDialogs::RunPending(MEditor& Editor)
{
    FSceneDialogsData& Data = GetData(Editor);
    const ESceneDialogsPending What = Data.Pending;
    Data.Pending = ESceneDialogsPending::None;
    switch (What)
    {
    case ESceneDialogsPending::None:
        break;
    case ESceneDialogsPending::New:
        Editor.RunCommand("scene.new", MCommandArguments().SetArgument("discard", "true"));
        break;
    case ESceneDialogsPending::Quit:
        Editor.GetApplication().RequestExit();
        break;
    case ESceneDialogsPending::Open:
    {
        MCommandArguments Arguments;
        Arguments.SetArgument("scene", Data.PendingReference).SetArgument("discard", "true");
        if (const TOptional<FCommandResult> Result = Editor.RunCommand("scene.open", Arguments); Result.IsSet())
        {
            SUI::Notify(EUINotify::Info, Result->Message);
        }
        break;
    }
    }
}

FSceneDialogsData& FSceneDialogs::GetData(const MEditor& Editor)
{
    return Editor.GetTool<MSceneDialogsTool>().Data;
}
