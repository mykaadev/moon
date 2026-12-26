#include "Editor/Tasks/Tools/MTasksTool.h"

#include "Application/Console/Objects/MConsole.h"
#include "Application/Objects/MApplication.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

static constexpr FLogCategory LogEditorTasks = FLogCategory("EditorTasks");

MTasksTool::MTasksTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    RegisterCommands();
}

MTasksTool::~MTasksTool()
{
    CancelAll(Data);
}

void MTasksTool::RegisterCommands()
{
    FCommandDesc ListCommand("task.list", "List Background Tasks");
    ListCommand.Category = "Task";
    ListCommand.Description = "Prints each background task, such as a build: its number, what it does, how far it got and "
                              "whether it can be stopped.";
    ListCommand.bReadsOnly = true;
    ListCommand.Run = [this](const FCommandArguments&)
    {
        return FCommandResult(Describe(Data));
    };
    RegisterCommand(MoveTemp(ListCommand));

    FCommandDesc CancelCommand("task.cancel", "Cancel Background Task");
    CancelCommand.Category = "Task";
    CancelCommand.Description =
        "Stops a background task, or every task that can be stopped.";
    CancelCommand.Inputs.Add(
        FCommandInput::MakeOptional("id", "number", "The task's number, as task.list prints it"));
    CancelCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunCancel(Arguments);
    };
    RegisterCommand(MoveTemp(CancelCommand));
}

TResult<FCommandResult> MTasksTool::RunCancel(const FCommandArguments& Arguments)
{
    if (const FString* const Id = Arguments.FindArgument("id"))
    {
        const TOptional<int32> Number = Id->ToInt32();
        if (!Number.IsSet())
        {
            return MakeError("--id takes a task's number, as task.list prints it, not '{}'.", *Id);
        }
        ENGINE_RETURN_IF_ERROR(Cancel(Data, Number.GetValue()));
        return FCommandResult(FString::Format("Canceled task {}.", Number.GetValue()));
    }
    return FCommandResult(FString::Format("Canceled {}.", FString::FormatCount(CancelEach(Data), "task", "tasks")));
}

int32 MTasksTool::Start(FEditorTaskData& Data, FEditorTask Task)
{
    Task.Id = Data.NextId++;
    const int32 Id = Task.Id;
    Data.Tasks.Add(MoveTemp(Task));
    return Id;
}

int32 MTasksTool::Start(FEditorTask Task)
{
    return Start(Data, MoveTemp(Task));
}

void MTasksTool::Update()
{
    for (const FString& Failure : Advance(Data))
    {
        LLogLibrary::Error(LogEditorTasks, "{}", Failure);
        Editor.GetApplication().GetConsole().Print(Failure, EConsoleTone::Error);
    }
}

TArray<FString> MTasksTool::Advance(FEditorTaskData& Data)
{
    TArray<FString> Failures;
    for (int32 Index = 0; Index < Data.Tasks.Num();)
    {
        FEditorTask& Task = Data.Tasks[Index];
        if (!Task.Update || Task.Update(Task))
        {
            ++Index;
            continue;
        }
        if (!Task.Error.IsEmpty())
        {
            Failures.Add(FString::Format("'{}' failed: {}", Task.Text, Task.Error));
        }
        Data.Tasks.RemoveAt(Index);
    }
    return Failures;
}

TResult<void> MTasksTool::Cancel(FEditorTaskData& Data, int32 Id)
{
    const FEditorTask* const Task = Data.Tasks.FindByPredicate([Id](const FEditorTask& Other)
    {
        return Other.Id == Id;
    });
    if (Task == nullptr)
    {
        return MakeError("No background task is numbered {}.", Id);
    }
    if (!Task->Cancel)
    {
        return MakeError("'{}' cannot be stopped.", Task->Text);
    }
    Task->Cancel();
    return {};
}

void MTasksTool::CancelAll(FEditorTaskData& Data)
{
    CancelEach(Data);
    Data.Tasks.SetNum(0);
}

void MTasksTool::Remove(FEditorTaskData& Data, int32 Id)
{
    Data.Tasks.RemoveAll([Id](const FEditorTask& Task)
    {
        return Task.Id == Id;
    });
}

void MTasksTool::Remove(int32 Id)
{
    Remove(Data, Id);
}

FString MTasksTool::GetStepText(const FEditorTask& Task)
{
    return Task.Total > 0 ? FString::Format("{} / {}", Task.Done, Task.Total) : FString();
}

FString MTasksTool::Describe(const FEditorTaskData& Data)
{
    if (Data.Tasks.IsEmpty())
    {
        return "No background tasks.";
    }
    TArray<FString> Lines;
    for (const FEditorTask& Task : Data.Tasks)
    {
        const FString Steps = GetStepText(Task);
        Lines.Add(FString::Format("{}  {}{}{}", Task.Id, Task.Text, Steps.IsEmpty() ? FString() : FString::Format("  {}", Steps),
            Task.Cancel ? FString() : FString("  (cannot be stopped)")));
    }
    return FString::Join(Lines, "\n");
}

int32 MTasksTool::CancelEach(const FEditorTaskData& Data)
{
    int32 Canceled = 0;
    for (const FEditorTask& Task : Data.Tasks)
    {
        if (Task.Cancel)
        {
            Task.Cancel();
            ++Canceled;
        }
    }
    return Canceled;
}
