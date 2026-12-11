#include "SceneDialogs/Library/FSceneDialogs.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Console/MConsole.h"
#include "Documents/MEditorDocument.h"
#include "MEditor.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scripts/Library/FEditorScripts.h"
#include "UI/Widgets/SUI.h"

void FSceneDialogs::New(MEditor& Editor)
{
    Editor.GetSceneDialogsData().Pending = ESceneDialogsPending::New;
    AskOrRun(Editor);
}

void FSceneDialogs::Open(MEditor& Editor, FStringView Reference)
{
    FSceneDialogsData& Data = Editor.GetSceneDialogsData();
    Data.Pending = ESceneDialogsPending::Open;
    Data.PendingReference = FString(Reference);
    AskOrRun(Editor);
}

void FSceneDialogs::Quit(MEditor& Editor)
{
    Editor.GetSceneDialogsData().Pending = ESceneDialogsPending::Quit;
    AskOrRun(Editor);
}

void FSceneDialogs::ShowOpen(MEditor& Editor)
{
    FSceneDialogsData& Data = Editor.GetSceneDialogsData();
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
    if (const TOptional<FCommandResult> Result = Editor.RunCommand("file.saveAll"); Result.IsSet())
    {
        SUI::Notify(EUINotify::Success, Result->Message);
        if (Editor.GetSceneDialogsData().Pending != ESceneDialogsPending::None)
        {
            RunPending(Editor);
        }
    }
}

void FSceneDialogs::ShowSaveAs(MEditor& Editor)
{
    FSceneDialogsData& Data = Editor.GetSceneDialogsData();
    Data.Name = Editor.GetSceneDocument().IsUntitled() ? FString("NewScene")
                                                       : FString::Format("{}Copy", Editor.GetSceneDocument().GetName());
    Data.OpenNext = FString(SaveAsDialogId);
}

FString FSceneDialogs::TakeDialogToOpen(MEditor& Editor)
{
    FSceneDialogsData& Data = Editor.GetSceneDialogsData();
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
    Editor.GetSceneDialogsData().Pending = ESceneDialogsPending::None;
}

const FString& FSceneDialogs::GetName(MEditor& Editor)
{
    return Editor.GetSceneDialogsData().Name;
}

void FSceneDialogs::SetName(MEditor& Editor, FStringView Name)
{
    Editor.GetSceneDialogsData().Name = FString(Name);
}

FSceneNameCheck FSceneDialogs::CheckName(MEditor& Editor)
{
    const FString& Name = Editor.GetSceneDialogsData().Name;
    const bool bValid = MSceneDocument::ValidateName(Name).IsOk();
    return {.bValid = bValid,
        .Hint =
            bValid ? FString::Format("Scenes/{}", Name) : FString("Letters, digits, _ and -, starting with a letter"),
        .Tone = bValid ? EUITone::Faint : EUITone::Warning};
}

void FSceneDialogs::ConfirmSaveAs(MEditor& Editor)
{
    FSceneDialogsData& Data = Editor.GetSceneDialogsData();
    if (const TOptional<FCommandResult> Result =
            Editor.RunCommand("scene.saveAs", MCommandArguments().Set("name", Data.Name));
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
    const MAssetRegistry& Registry = Editor.GetApplication().Get<MAssetRegistry>();
    const FAssetId Open = Editor.GetActiveFile().GetAssetId();
    TArray<FSceneChoice> Scenes;
    for (const FAssetEntry& Entry : Registry.GetEntries(EAssetType::Scene))
    {
        Scenes.Add({.Id = Entry.Id,
            .Name = MAssetRegistry::GetDisplayName(Entry),
            .Path = Registry.GetDisplayPath(Entry),
            .bOpen = Entry.Id == Open});
    }
    Scenes.Sort([](const FSceneChoice& Left, const FSceneChoice& Right)
    {
        return Left.Path < Right.Path;
    });
    return Scenes;
}

FAssetId FSceneDialogs::GetChosen(MEditor& Editor)
{
    return Editor.GetSceneDialogsData().Chosen;
}

void FSceneDialogs::Choose(MEditor& Editor, FAssetId Scene)
{
    Editor.GetSceneDialogsData().Chosen = Scene;
}

void FSceneDialogs::OpenChosen(MEditor& Editor)
{
    Open(Editor, Editor.GetSceneDialogsData().Chosen.ToString());
}

void FSceneDialogs::AskOrRun(MEditor& Editor)
{
    // Quitting loses every open document's changes; the other actions only the scene's
    int32 Unsaved = Editor.GetSceneDocument().GetUnsavedCount();
    if (Editor.GetSceneDialogsData().Pending == ESceneDialogsPending::Quit)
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
        Editor.GetSceneDialogsData().Pending = ESceneDialogsPending::None;
        Editor.GetApplication().GetConsole().Print(
            FString::Format("{} not saved: save or revert them first.", FString::FormatCount(Unsaved, "change is", "changes are")),
            EConsoleTone::Error);
        return;
    }
    if (Unsaved > 0)
    {
        Editor.GetSceneDialogsData().OpenNext = FString(SavePromptId);
        return;
    }
    RunPending(Editor);
}

void FSceneDialogs::RunPending(MEditor& Editor)
{
    FSceneDialogsData& Data = Editor.GetSceneDialogsData();
    const ESceneDialogsPending What = Data.Pending;
    Data.Pending = ESceneDialogsPending::None;
    switch (What)
    {
    case ESceneDialogsPending::None:
        break;
    case ESceneDialogsPending::New:
        Editor.RunCommand("scene.new", MCommandArguments().Set("discard", "true"));
        break;
    case ESceneDialogsPending::Quit:
        Editor.GetApplication().RequestExit();
        break;
    case ESceneDialogsPending::Open:
    {
        MCommandArguments Arguments;
        Arguments.Set("scene", Data.PendingReference).Set("discard", "true");
        if (const TOptional<FCommandResult> Result = Editor.RunCommand("scene.open", Arguments); Result.IsSet())
        {
            SUI::Notify(EUINotify::Info, Result->Message);
        }
        break;
    }
    }
}
