#include "Editor/SceneDialogs/Tools/MSceneDialogsTool.h"

#include "Application/Console/Objects/MConsole.h"
#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Scripts/Tools/MScriptsTool.h"
#include "EditorFramework/Documents/Objects/MEditorDocument.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Types/FWorldAssetTypes.h"

// How many unsaved objects of a document a dialog names
static constexpr int32 MaxListedNames = 6;

MSceneDialogsTool::MSceneDialogsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Dialogs(InEditor)
{
    FCommandDesc QuitCommand("file.quit", "Quit");
    QuitCommand.Category = "File";
    QuitCommand.Description = "Closes the editor.";
    QuitCommand.Shortcut = "Ctrl Q";
    QuitCommand.Run = [this](const FCommandArguments&) -> TResult<FCommandResult>
    {
        ENGINE_RETURN_IF_ERROR(Quit());
        return FCommandResult();
    };
    RegisterCommand(MoveTemp(QuitCommand));
}

void MSceneDialogsTool::DrawOverlay()
{
    Dialogs.Draw();
}

TResult<void> MSceneDialogsTool::New()
{
    Data.Pending = ESceneDialogsPending::New;
    return AskOrRun();
}

TResult<void> MSceneDialogsTool::Open(FStringView Reference)
{
    Data.Pending = ESceneDialogsPending::Open;
    Data.PendingReference = FString(Reference);
    return AskOrRun();
}

TResult<void> MSceneDialogsTool::Quit()
{
    Data.Pending = ESceneDialogsPending::Quit;
    return AskOrRun();
}

TResult<void> MSceneDialogsTool::CloseTab(int32 Index)
{
    Data.Pending = ESceneDialogsPending::CloseTab;
    Data.PendingTab = Index;
    return AskOrRun();
}

TArray<MEditorDocument*> MSceneDialogsTool::GetClosing()
{
    const TArray<MEditorDocument*> Documents = Editor.GetDocuments();
    if (Data.Pending == ESceneDialogsPending::Quit)
    {
        return Documents;
    }
    const int32 Index = Data.Pending == ESceneDialogsPending::CloseTab ? Data.PendingTab : 0;
    return Documents.IsValidIndex(Index) ? TArray<MEditorDocument*>{Documents[Index]} : TArray<MEditorDocument*>();
}

void MSceneDialogsTool::ShowOpen()
{
    const TArray<FSceneChoice> Scenes = GetScenes();
    Data.Chosen = Scenes.IsEmpty() ? FAssetId() : Scenes[0].Id;
    Data.OpenNext = FString(OpenDialogId);
}

void MSceneDialogsTool::SaveAll()
{
    if (Editor.GetSceneDocument().IsUntitled())
    {
        ShowSaveAs();
        Data.bSaveAll = true;
        return;
    }
    RunSaveAll(false);
}

void MSceneDialogsTool::SaveOver()
{
    RunSaveAll(true);
}

void MSceneDialogsTool::TakeFromDisk()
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
            LUILibrary::Notify(EUINotify::Error, Opened.GetError().Message);
            Cancel();
            return;
        }
    }
    SaveAll();
}

const FUnsavedSummary& MSceneDialogsTool::GetConflicts()
{
    return Data.Conflicts;
}

void MSceneDialogsTool::RunSaveAll(bool bForce)
{
    FCommandArguments Arguments;
    if (bForce)
    {
        Arguments.SetArgument("force", "true");
    }
    const TResult<FCommandResult> Result = Editor.GetCommands().Run("file.saveAll", Arguments, EChangeSource::Editor);
    if (Result.IsOk())
    {
        LUILibrary::Notify(EUINotify::Success, Result->Message);
        if (Data.Pending != ESceneDialogsPending::None)
        {
            (void)RunPending();
        }
        return;
    }

    // The save itself looks for conflicts, so they are listed only when it was refused, and what waits still waits for
    // the answer. A command file or another program is not there to answer, so its save fails with the reason instead
    if (!bForce && !Editor.IsUnattended() && FindConflicts())
    {
        Data.OpenNext = FString(ConflictPromptId);
        return;
    }
    LUILibrary::Notify(EUINotify::Warning, Result.GetError().Message);
    Cancel();
}

bool MSceneDialogsTool::FindConflicts()
{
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
        AddNames(Found.List, Documents.Last(), Names);
    }
    Found.Summary = FString::Format("Another program changed {} while you had unsaved changes. Overwrite with My "
                                    "Changes writes the objects you changed over the files and takes the other changes. "
                                    "Discard Mine and Reload loses your changes.",
        FString::Join(Documents, ", "));
    Data.Conflicts = MoveTemp(Found);
    return !Documents.IsEmpty();
}

void MSceneDialogsTool::ShowSaveAs()
{
    Data.Name = Editor.GetSceneDocument().IsUntitled() ? FString("NewScene")
                                                       : FString::Format("{}Copy", Editor.GetSceneDocument().GetName());
    Data.bSaveAll = false;
    Data.OpenNext = FString(SaveAsDialogId);
}

FString MSceneDialogsTool::TakeDialogToOpen()
{
    FString Dialog = MoveTemp(Data.OpenNext);
    Data.OpenNext.Clear();
    return Dialog;
}

FUnsavedSummary MSceneDialogsTool::DescribeUnsaved()
{
    // Each document with the names of its unsaved objects, the first six of them
    FUnsavedSummary Summary;
    TArray<FString> Where;
    int32 Count = 0;
    for (MEditorDocument* const Document : GetClosing())
    {
        MSceneDocument& File = Document->GetFile();
        const TArray<FString> Names = File.GetUnsavedNames();
        if (Names.IsEmpty())
        {
            continue;
        }
        Count += Names.Num();
        Where.Add(File.GetName());
        AddNames(Summary.List, File.GetName(), Names);
    }
    Summary.Summary = FString::Format("{} in {} {} unsaved changes.", FString::FormatCount(Count, "object", "objects"),
        FString::Join(Where, ", "), Count == 1 ? "has" : "have");
    return Summary;
}

void MSceneDialogsTool::AddNames(FString& List, FStringView Document, const TArray<FString>& Names)
{
    List.Append(FString::Format("{}{}  ", List.IsEmpty() ? "" : "\n", Document));
    for (int32 Index = 0; Index < Names.Num() && Index < MaxListedNames; ++Index)
    {
        List.Append(FString::Format("{}{}", Index == 0 ? "" : ", ", Names[Index]));
    }
    List.Append(Names.Num() > MaxListedNames ? FString::Format(" and {} more", Names.Num() - MaxListedNames) : FString());
}

void MSceneDialogsTool::Discard()
{
    (void)RunPending();
}

void MSceneDialogsTool::Cancel()
{
    Data.Pending = ESceneDialogsPending::None;
}

const FString& MSceneDialogsTool::GetName()
{
    return Data.Name;
}

void MSceneDialogsTool::SetName(FStringView Name)
{
    Data.Name = FString(Name);
}

FSceneNameCheck MSceneDialogsTool::CheckName()
{
    const FString& Name = Data.Name;
    const bool bValid = MSceneDocument::ValidateName(Name).IsOk();
    FSceneNameCheck Check;
    Check.bValid = bValid;
    Check.Hint = bValid ? FString::Format("Scenes/{}", Name) : FString("Letters, digits, _ and -, starting with a letter");
    Check.Tone = bValid ? EUITone::Faint : EUITone::Warning;
    return Check;
}

void MSceneDialogsTool::ConfirmSaveAs()
{
    if (const TOptional<FCommandResult> Result =
            Editor.RunCommand("scene.saveAs", FCommandArguments().SetArgument("name", Data.Name));
        Result.IsSet())
    {
        LUILibrary::Notify(EUINotify::Success, Result->Message);

        // Only the scene is saved now; the changed prefabs follow, and then what waited
        if (Data.bSaveAll && CountUnsaved(Editor.GetDocuments()) > 0)
        {
            SaveAll();
            return;
        }
        if (Data.Pending != ESceneDialogsPending::None)
        {
            (void)RunPending();
        }
        return;
    }
    Data.Pending = ESceneDialogsPending::None;
}

TArray<FSceneChoice> MSceneDialogsTool::GetScenes()
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetId Open = Editor.GetSceneDocument().GetAssetId();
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

FAssetId MSceneDialogsTool::GetChosen()
{
    return Data.Chosen;
}

void MSceneDialogsTool::Choose(FAssetId Scene)
{
    Data.Chosen = Scene;
}

void MSceneDialogsTool::OpenChosen()
{
    (void)Open(Data.Chosen.ToString());
}

int32 MSceneDialogsTool::CountUnsaved(const TArray<MEditorDocument*>& Documents)
{
    int32 Count = 0;
    for (const MEditorDocument* const Document : Documents)
    {
        Count += Document->GetFile().GetUnsavedCount();
    }
    return Count;
}

TResult<void> MSceneDialogsTool::AskOrRun()
{
    const int32 Unsaved = CountUnsaved(GetClosing());
    if (Unsaved > 0 && Editor.IsUnattended())
    {
        Data.Pending = ESceneDialogsPending::None;
        const FString Why = FString::Format("{} not saved: save or revert them first.", FString::FormatCount(Unsaved, "change is", "changes are"));

        // A typed command and another program get the reason from the command. A button that a command file presses gives none
        const TOptional<EChangeSource> Source = Editor.GetCommands().GetRunningSource();
        if (!Source.IsSet() || Source.GetValue() == EChangeSource::Editor)
        {
            Editor.GetApplication().GetConsole().Print(Why, EConsoleTone::Error);
        }
        return MakeError("{}", Why);
    }
    if (Unsaved > 0)
    {
        Data.OpenNext = FString(SavePromptId);
        return {};
    }
    return RunPending();
}

TResult<void> MSceneDialogsTool::RunPending()
{
    const ESceneDialogsPending What = Data.Pending;
    Data.Pending = ESceneDialogsPending::None;
    switch (What)
    {
    case ESceneDialogsPending::None:
        break;
    case ESceneDialogsPending::New:
        Editor.RunCommand("scene.new", FCommandArguments().SetArgument("discard", "true"));
        break;
    case ESceneDialogsPending::Quit:
        Editor.GetApplication().RequestExit();
        break;
    case ESceneDialogsPending::CloseTab:
        Editor.CloseDocument(Data.PendingTab);
        break;
    case ESceneDialogsPending::Open:
    {
        FCommandArguments Arguments;
        Arguments.SetArgument("scene", Data.PendingReference).SetArgument("discard", "true");
        const TOptional<FCommandResult> Result = Editor.RunCommand("scene.open", Arguments);
        if (!Result.IsSet())
        {
            return MakeError("The scene did not open. The Output Log tells why.");
        }
        LUILibrary::Notify(EUINotify::Info, Result->Message);
        break;
    }
    }
    return {};
}
