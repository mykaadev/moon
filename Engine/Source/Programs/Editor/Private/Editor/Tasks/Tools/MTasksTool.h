#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Tasks/Types/FEditorTaskData.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The editor's background tasks as a tool: it registers task.list and task.cancel
class MTasksTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.Tasks");

    /** The background tasks of InEditor */
    explicit MTasksTool(class MEditor& InEditor);

    /** Stops every task that can be stopped */
    ~MTasksTool() override;

    /** Advances every task by a frame */
    void Update() override;

    /** Adds Task to the list with the next number, which it returns */
    static int32 Start(FEditorTaskData& Data, FEditorTask Task);

    /** Adds Task to the tasks of Editor with the next number, which it returns */
    int32 Start(FEditorTask Task);

    /** Advances every task by a frame, drops the ended ones, and returns why failed ones did */
    static TArray<FString> Advance(FEditorTaskData& Data);

    /** Stops the task numbered Id; fails when no task has that number or it cannot be stopped */
    static TResult<void> Cancel(FEditorTaskData& Data, int32 Id);

    /** Stops every task that can be stopped and empties the list, as when the editor closes */
    static void CancelAll(FEditorTaskData& Data);

    /** Drops the task numbered Id without stopping it; nothing when no task has that number */
    static void Remove(FEditorTaskData& Data, int32 Id);

    /** Drops the task numbered Id from the tasks of Editor without stopping it */
    void Remove(int32 Id);

    /** The running tasks of Editor, oldest first */
    [[nodiscard]] const TArray<FEditorTask>& GetTasks() const { return Data.Tasks; }

    /** The steps of Task as "12 / 340", or empty while they are not known */
    [[nodiscard]] static FString GetStepText(const FEditorTask& Task);

    /** One line per running task: its number, its text, its steps and whether it can be stopped */
    [[nodiscard]] static FString Describe(const FEditorTaskData& Data);

private: // Functions
    /** Registers task.list and task.cancel through Tool */
    void RegisterCommands();

    /** Stops the task numbered id of Arguments, or every task that can be stopped, for task.cancel */
    TResult<struct FCommandResult> RunCancel(const class FCommandArguments& Arguments);

    /** Stops every task that can be stopped and returns how many it stopped */
    static int32 CancelEach(const FEditorTaskData& Data);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The running tasks */
    FEditorTaskData Data;
};
