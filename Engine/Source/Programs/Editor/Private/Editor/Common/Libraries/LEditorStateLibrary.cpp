#include "Editor/Common/Libraries/LEditorStateLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Tasks/Tools/MTasksTool.h"
#include "EditorFramework/Documents/Objects/MEditorDocument.h"

void LEditorStateLibrary::RegisterCommand(MEditor& Editor, MCommandRegistry& Commands)
{
    FCommandDesc State("editor.state", "Show Editor State");
    State.Category = "Editor";
    State.Description = "Tells what is open, selected, playing, unsaved and running in the background.";
    State.bReadsOnly = true;
    State.Run = [&Editor](const FCommandArguments&)
    {
        FCommandResult Result;
        Result.Table = Describe(Editor);
        return Result;
    };
    Commands.Register(MoveTemp(State));
}

FCommandTable LEditorStateLibrary::Describe(MEditor& Editor)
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
    for (const FEditorTask& Task : Editor.GetTool<MTasksTool>().GetTasks())
    {
        Tasks.Add(Task.Text);
    }
    const TArray<FEntity> Entities = Editor.GetSelectedEntities();
    const TArray<FString> Selected = LWorldCommandsLibrary::GetReferences(Entities);
    const MSceneDocument& File = Editor.GetActiveFile();
    FCommandTable Table;
    Table.Columns = {"Name", "Value"};
    Table.Rows = {
        {"Project", FString(Editor.GetProjectName())},
        {"Open", FString::Format("{} {}", File.IsPrefab() ? "prefab" : "scene", File.GetName())},
        {"Game", DescribePlay(Editor)},
        {"Speed", FString::Format("{}", Editor.GetPlay().GetTimeScale())},
        {"Selected", FString::Join(Selected, ", ")},
        {"Unsaved", FString::Join(Unsaved, ", ")},
        {"Tasks", FString::Join(Tasks, ", ")},
        {"Loading", Editor.GetApplication().IsLoading() ? "yes" : "no"},
    };
    return Table;
}

FString LEditorStateLibrary::DescribePlay(const MEditor& Editor)
{
    if (!Editor.IsPlaying())
    {
        return "stopped";
    }
    const FStringView What = Editor.GetPlay().IsSimulatingPrefab() ? "simulating a prefab" : "playing";
    return FString::Format("{}{}", What, Editor.GetPlay().IsPaused() ? ", paused" : "");
}
