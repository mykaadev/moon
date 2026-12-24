#include "Common/Library/FEditorState.h"

#include "Application/MApplication.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Documents/MEditorDocument.h"
#include "MEditor.h"
#include "SceneEditing/MSceneDocument.h"
#include "Tasks/Library/FEditorTasks.h"

void FEditorState::RegisterCommand(MEditor& Editor, MCommands& Commands)
{
    FCommandDesc State("editor.state", "Show Editor State");
    State.Category = "Editor";
    State.Description = "Tells what is open, selected, playing, unsaved and running in the background.";
    State.bReadsOnly = true;
    State.Run = [&Editor](const MCommandArguments&)
    {
        FCommandResult Result;
        Result.Table = Describe(Editor);
        return Result;
    };
    Commands.Register(MoveTemp(State));
}

FCommandTable FEditorState::Describe(MEditor& Editor)
{
    TArray<FString> Unsaved;
    for (MEditorDocument* const Document : Editor.GetDocuments())
    {
        if (const int32 Count = Document->GetFile().GetUnsavedCount(); Count > 0)
        {
            Unsaved.Add(FString::Format("{} ({})", Document->GetFile().GetName(), FString::FormatCount(Count, "change", "changes")));
        }
    }
    TArray<FString> Tasks;
    for (const FEditorTask& Task : FEditorTasks::GetTasks(Editor))
    {
        Tasks.Add(Task.Text);
    }
    const TArray<MEntity> Entities = Editor.GetSelectedEntities();
    const TArray<FString> Selected = FWorldCommands::GetReferences(Entities);
    const MSceneDocument& File = Editor.GetActiveFile();
    FCommandTable Table;
    Table.Columns = {"Name", "Value"};
    Table.Rows = {
        {"Project", FString(Editor.GetProjectName())},
        {"Open", FString::Format("{} {}", File.IsPrefab() ? "prefab" : "scene", File.GetName())},
        {"Game", DescribePlay(Editor)},
        {"Speed", FString::Format("{}", Editor.GetTimeScale())},
        {"Selected", FString::Join(Selected, ", ")},
        {"Unsaved", FString::Join(Unsaved, ", ")},
        {"Tasks", FString::Join(Tasks, ", ")},
        {"Loading", Editor.GetApplication().IsLoading() ? "yes" : "no"},
    };
    return Table;
}

FString FEditorState::DescribePlay(const MEditor& Editor)
{
    if (!Editor.IsPlaying())
    {
        return "stopped";
    }
    const FStringView What = Editor.IsSimulatingPrefab() ? "simulating a prefab" : "playing";
    return FString::Format("{}{}", What, Editor.IsPaused() ? ", paused" : "");
}
