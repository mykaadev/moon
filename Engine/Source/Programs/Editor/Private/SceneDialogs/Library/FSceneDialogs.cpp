#include "SceneDialogs/Library/FSceneDialogs.h"

#include "Documents/MEditorDocument.h"

#include "Application/MApplication.h"
#include "MEditor.h"
#include "SceneEditing/MSceneDocument.h"
#include "UI/Widgets/SUI.h"

// The steps the public functions share
class FSceneDialogsSteps final
{
public: // Functions
    FSceneDialogsSteps() = delete;

    /** Asks before the waiting action when the scene has unsaved changes, or runs it now */
    static void AskOrRun(MEditor& Editor)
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
        if (Unsaved > 0)
        {
            Editor.GetSceneDialogsData().OpenNext = FString(FSceneDialogs::SavePromptId);
            return;
        }
        RunPending(Editor);
    }

    /** Runs the waiting action now, throwing unsaved changes away */
    static void RunPending(MEditor& Editor)
    {
        FSceneDialogsData& Data = Editor.GetSceneDialogsData();
        const ESceneDialogsPending What = Data.Pending;
        Data.Pending = ESceneDialogsPending::None;
        if (What == ESceneDialogsPending::New)
        {
            Editor.RunCommand("scene.new", MCommandArguments().Set("discard", "true"));
        }
        else if (What == ESceneDialogsPending::Quit)
        {
            Editor.GetApplication().RequestExit();
        }
        else if (What == ESceneDialogsPending::Open)
        {
            if (const TOptional<FCommandResult> Result = Editor.RunCommand("scene.open", MCommandArguments().Set("scene", Data.PendingReference).Set("discard", "true")); Result.IsSet())
            {
                SUI::Notify(EUINotify::Info, Result->Message);
            }
        }
    }
};

void FSceneDialogs::New(MEditor& Editor)
{
    Editor.GetSceneDialogsData().Pending = ESceneDialogsPending::New;
    FSceneDialogsSteps::AskOrRun(Editor);
}

void FSceneDialogs::Open(MEditor& Editor, FStringView Reference)
{
    FSceneDialogsData& Data = Editor.GetSceneDialogsData();
    Data.Pending = ESceneDialogsPending::Open;
    Data.PendingReference = FString(Reference);
    FSceneDialogsSteps::AskOrRun(Editor);
}

void FSceneDialogs::Quit(MEditor& Editor)
{
    Editor.GetSceneDialogsData().Pending = ESceneDialogsPending::Quit;
    FSceneDialogsSteps::AskOrRun(Editor);
}

void FSceneDialogs::ShowOpen(MEditor& Editor)
{
    FSceneDialogsData& Data = Editor.GetSceneDialogsData();
    const TArray<FString> Scenes = Editor.GetSceneDocument().ListScenes();
    Data.Chosen = Scenes.IsEmpty() ? FString() : Scenes[0];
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
            FSceneDialogsSteps::RunPending(Editor);
        }
    }
}

void FSceneDialogs::ShowSaveAs(MEditor& Editor)
{
    FSceneDialogsData& Data = Editor.GetSceneDialogsData();
    Data.Name = Editor.GetSceneDocument().IsUntitled() ? FString("NewScene") : FString::Format("{}Copy", Editor.GetSceneDocument().GetName());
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
    Summary.Summary = FString::Format("{} {} in {} {} unsaved changes.", Names.Num(), Names.Num() == 1 ? "object" : "objects", Scene.GetName(), Names.Num() == 1 ? "has" : "have");
    Summary.List = Scene.IsUntitled() ? FString("Untitled ") : FString::Format("{}  ", Scene.GetReference());
    for (int32 Index = 0; Index < Names.Num() && Index < 6; ++Index)
    {
        Summary.List.Append(FString::Format("{}{}", Index == 0 ? "" : ", ", Names[Index]));
    }
    Summary.List.Append(Names.Num() > 6 ? FString::Format(" and {} more", Names.Num() - 6) : FString());
    return Summary;
}

void FSceneDialogs::Discard(MEditor& Editor)
{
    FSceneDialogsSteps::RunPending(Editor);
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
    return {.bValid = bValid, .Hint = bValid ? FString::Format("Scenes/{}", Name) : FString("Letters, digits, _ and -, starting with a letter"), .Tone = bValid ? EUITone::Faint : EUITone::Warning};
}

void FSceneDialogs::ConfirmSaveAs(MEditor& Editor)
{
    FSceneDialogsData& Data = Editor.GetSceneDialogsData();
    if (const TOptional<FCommandResult> Result = Editor.RunCommand("scene.saveAs", MCommandArguments().Set("name", Data.Name)); Result.IsSet())
    {
        SUI::Notify(EUINotify::Success, Result->Message);
        if (Data.Pending != ESceneDialogsPending::None)
        {
            FSceneDialogsSteps::RunPending(Editor);
        }
        return;
    }
    Data.Pending = ESceneDialogsPending::None;
}

TArray<FString> FSceneDialogs::GetScenes(MEditor& Editor)
{
    return Editor.GetSceneDocument().ListScenes();
}

const FString& FSceneDialogs::GetChosen(MEditor& Editor)
{
    return Editor.GetSceneDialogsData().Chosen;
}

void FSceneDialogs::Choose(MEditor& Editor, FStringView Reference)
{
    Editor.GetSceneDialogsData().Chosen = FString(Reference);
}

void FSceneDialogs::OpenChosen(MEditor& Editor)
{
    Open(Editor, FString(Editor.GetSceneDialogsData().Chosen));
}
