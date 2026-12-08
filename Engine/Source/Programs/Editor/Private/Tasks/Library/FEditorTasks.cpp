#include "Tasks/Library/FEditorTasks.h"

#include "Commands/MCommandArguments.h"
#include "Commands/MCommands.h"
#include "MEditor.h"

void FEditorTasks::Register(MEditor& Editor)
{
    MCommands& Commands = Editor.GetCommands();
    Commands.Register({
        .Id = "task.list",
        .Title = "List Background Tasks",
        .Category = "Task",
        .Description = "Prints each background task, such as a build: its number, what it does, how far it got and "
                       "whether it can be stopped.",
        .Run = [&Editor](const MCommandArguments&) -> TResult<FCommandResult>
    {
        return FCommandResult{.Message = Describe(Editor.GetTaskData())};
    },
    });
    Commands.Register({
        .Id = "task.cancel",
        .Title = "Cancel Background Task",
        .Category = "Task",
        .Description = "Stops the background task numbered --id; left out, stops every task that can be stopped.",
        .Inputs = {{.Name = "id", .Type = "int32", .Description = "The task's number, as task.list prints it"}},
        .CanRun = [&Editor]()
    {
        return !Editor.GetTaskData().Tasks.IsEmpty();
    },
        .Run = [&Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        FEditorTaskData& Data = Editor.GetTaskData();
        if (const FString* const Id = Arguments.Find("id"))
        {
            const TOptional<int32> Number = Id->ToInt32();
            if (!Number.IsSet())
            {
                return MakeError("--id takes a task's number, as task.list prints it, not '{}'.", *Id);
            }
            ENGINE_RETURN_IF_ERROR(Cancel(Data, Number.GetValue()));
            return FCommandResult{.Message = FString::Format("Canceled task {}.", Number.GetValue())};
        }
        int32 Canceled = 0;
        for (const FEditorTask& Task : Data.Tasks)
        {
            if (Task.Cancel)
            {
                Task.Cancel();
                ++Canceled;
            }
        }
        return FCommandResult{.Message = FString::Format("Canceled {}.", FString::FormatCount(Canceled, "task", "tasks"))};
    },
    });
}

int32 FEditorTasks::Start(FEditorTaskData& Data, FEditorTask Task)
{
    Task.Id = Data.NextId++;
    const int32 Id = Task.Id;
    Data.Tasks.Add(MoveTemp(Task));
    return Id;
}

void FEditorTasks::Update(FEditorTaskData& Data)
{
    for (int32 Index = 0; Index < Data.Tasks.Num();)
    {
        FEditorTask& Task = Data.Tasks[Index];
        if (!Task.Update || Task.Update(Task))
        {
            ++Index;
            continue;
        }
        Data.Tasks.RemoveAt(Index);
    }
}

TResult<void> FEditorTasks::Cancel(FEditorTaskData& Data, int32 Id)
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

void FEditorTasks::CancelAll(FEditorTaskData& Data)
{
    for (const FEditorTask& Task : Data.Tasks)
    {
        if (Task.Cancel)
        {
            Task.Cancel();
        }
    }
    Data.Tasks.SetNum(0);
}

float FEditorTasks::GetFraction(const FEditorTask& Task)
{
    return Task.Total > 0 ? FMath::Clamp(static_cast<float>(Task.Done) / static_cast<float>(Task.Total), 0.0f, 1.0f) : 0.0f;
}

FString FEditorTasks::GetStepText(const FEditorTask& Task)
{
    return Task.Total > 0 ? FString::Format("{} / {}", Task.Done, Task.Total) : FString();
}

FString FEditorTasks::Describe(const FEditorTaskData& Data)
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
