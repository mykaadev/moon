#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Tasks/Types/FEditorTaskData.h"

// The editor's one list of background tasks, each advanced once a frame
class LEditorTasksLibrary final
{
public: // Functions
    LEditorTasksLibrary() = delete;

    /** Registers task.list and task.cancel through Tool */
    static void RegisterCommands(class MEditorTool& Tool, class MEditor& Editor);

    /** Adds Task to the list with the next number, which it returns */
    static int32 Start(FEditorTaskData& Data, FEditorTask Task);

    /** Adds Task to the tasks of Editor with the next number, which it returns */
    static int32 Start(class MEditor& Editor, FEditorTask Task);

    /** Advances every task by a frame, drops ended ones and prints why failed ones failed */
    static void Update(class MEditor& Editor);

    /** Advances every task by a frame, drops the ended ones, and returns why failed ones did */
    static TArray<FString> Advance(FEditorTaskData& Data);

    /** Stops the task numbered Id; fails when no task has that number or it cannot be stopped */
    static TResult<void> Cancel(FEditorTaskData& Data, int32 Id);

    /** Stops every task that can be stopped and empties the list, as when the editor closes */
    static void CancelAll(FEditorTaskData& Data);

    /** Drops the task numbered Id without stopping it; nothing when no task has that number */
    static void Remove(FEditorTaskData& Data, int32 Id);

    /** Drops the task numbered Id from the tasks of Editor without stopping it */
    static void Remove(class MEditor& Editor, int32 Id);

    /** The running tasks of Editor, oldest first */
    [[nodiscard]] static const TArray<FEditorTask>& GetTasks(const class MEditor& Editor) { return GetData(Editor).Tasks; }

    /** The steps of Task as "12 / 340", or empty while they are not known */
    [[nodiscard]] static FString GetStepText(const FEditorTask& Task);

    /** One line per running task: its number, its text, its steps and whether it can be stopped */
    [[nodiscard]] static FString Describe(const FEditorTaskData& Data);

private:
    /** Stops the task numbered id of Arguments, or every task that can be stopped, for task.cancel */
    static TResult<struct FCommandResult> RunCancel(class MEditor& Editor, const class FCommandArguments& Arguments);

    /** The background tasks of Editor, kept by its tasks tool */
    [[nodiscard]] static FEditorTaskData& GetData(const class MEditor& Editor);

    /** Stops every task that can be stopped and returns how many it stopped */
    static int32 CancelEach(const FEditorTaskData& Data);
};
