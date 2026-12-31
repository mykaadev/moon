#include "McpEditor/Assistants/Objects/MAssistantWork.h"

#include "Authoring/Transactions/Objects/MHistory.h"
#include "Core/Commands/Interfaces/ICommandHistory.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Json/Libraries/LJsonReaderLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Strings/Libraries/LBase64Library.h"
#include "McpEditor/Assistants/Libraries/LAssistantCallsLibrary.h"

MAssistantWork::MAssistantWork(MCommandRegistry& InCommands, EAssistantAccess Access, FStringView Request)
    : Commands(InCommands), StartedAt(LSystemLibrary::GetMonotonicNanoseconds())
{
    const TResult<FJsonValue> Read = LJsonReaderLibrary::Read(Request);
    if (Read.IsError())
    {
        Call.Request = "?";
        Finish(Read.GetError());
        return;
    }
    Call.Client = Read->FindText("client");
    const FString Tool = Read->FindText("tool");
    const FJsonValue* const Given = Read->Find("inputs");
    const FJsonValue Inputs = Given != nullptr ? *Given : FJsonValue();
    if (Tool == "find_commands")
    {
        const FString Words = Inputs.FindText("id") + Inputs.FindText("search");
        Call.Request = Words.IsEmpty() ? FString("Find commands") : FString::Format("Find commands: {}", Words);
        TResult<FString> Found = LAssistantCallsLibrary::FindCommands(Commands, Inputs);
        if (Found.IsError())
        {
            Finish(Found.GetError());
            return;
        }
        Answers.Add(Found.StealValue());
        Finish({});
        return;
    }
    if (Tool != "read" && Tool != "change")
    {
        Call.Request = Tool;
        Finish(MakeError("This editor has no tool '{}'. Build the project again, so that the editor and its tool are the same age.", Tool));
        return;
    }
    Call.bChanges = Tool == "change";
    if (const TResult<void> List = ReadCommands(Inputs, Access); List.IsError())
    {
        Finish(List);
    }
}

TResult<void> MAssistantWork::ReadCommands(const FJsonValue& Inputs, EAssistantAccess Access)
{
    Call.Request = Call.bChanges ? "Change" : "Read";
    const FJsonValue* const List = Inputs.Find("commands");
    if (List == nullptr || List->Type != EJsonType::Array || List->Items.IsEmpty())
    {
        return MakeError("The input 'commands' is a list of commands, such as [{{\"id\":\"entity.list\"}}].");
    }
    for (const FJsonValue& Item : List->Items)
    {
        Ids.Add(Item.FindText("id"));
    }
    Call.Request = FString::Join(Ids, ", ");
    for (const FString& Id : Ids)
    {
        FAssistantStep Step;
        Step.Line = Id;
        Call.Steps.Add(MoveTemp(Step));
    }
    for (int32 Index = 0; Index < Ids.Num(); ++Index)
    {
        const FString& Id = Ids[Index];
        const FCommandDesc* const Command = Commands.FindCommand(Id);
        if (Command == nullptr)
        {
            return MakeError("Nothing ran: there is no command '{}'. Look for it with find_commands.", Id);
        }
        if (Access == EAssistantAccess::Off || (Access == EAssistantAccess::Read && !Command->bReadsOnly))
        {
            return MakeError("Nothing ran: {} can change something, and the person allows only reading. They can choose Full in "
                             "Window > AI Assistants.", Id);
        }
        if (!Call.bChanges && !Command->bReadsOnly)
        {
            return MakeError("Nothing ran: {} can change something. Use the tool change for it.", Id);
        }
        if (const TResult<FCommandArguments> Read = LAssistantCallsLibrary::ReadInputs(*Command, List->Items[Index]); Read.IsOk() && !Read->GetValues().IsEmpty())
        {
            Call.Steps[Index].Line = FString::Format("{} {}", Id, Read->ToString());
        }
    }
    Title = Inputs.FindText("title");
    Call.Request = Title.IsEmpty() ? Call.Request : Title;
    Items = List->Items;
    return {};
}

bool MAssistantWork::Update(bool bLoading, bool bDragging)
{
    if (bDone)
    {
        return true;
    }
    if (Later)
    {
        TOptional<TResult<FCommandResult>> Ended = Later();
        if (!Ended.IsSet())
        {
            return false;
        }
        Later = nullptr;
        const TResult<void> Added = AddAnswer(Next, MoveTemp(Ended.GetValue()));
        Next += Added.IsOk() ? 1 : 0;
        if (Added.IsError() || Next == Items.Num())
        {
            Finish(Added);
            return true;
        }
    }
    Waits = GetReasonToWait(bLoading, bDragging);
    if (!Waits.IsEmpty())
    {
        WaitStart = WaitStart == 0 ? LSystemLibrary::GetMonotonicNanoseconds() : WaitStart;
        if (LSystemLibrary::GetSecondsSince(WaitStart) > MaxWaitSeconds)
        {
            Finish(MakeError("{} after {} seconds, so {} did not run. Try again.", Waits, MaxWaitSeconds, Ids[Next]));
        }
        return bDone;
    }
    WaitStart = 0;
    do
    {
        if (const TResult<void> Done = RunNext(); Done.IsError())
        {
            Finish(Done);
        }
        else if (Next == Items.Num())
        {
            Finish({});
        }
    } while (!bDone && !Later && !Call.bChanges);
    return bDone;
}

void MAssistantWork::Stop(FStringView Reason)
{
    if (!bDone)
    {
        Call.bStopped = true;
        Finish(Ids.IsValidIndex(Next) ? MakeError("{} {} did not {}.", Reason, Ids[Next], Later ? "end" : "run") : MakeError("{}", Reason));
    }
}

FString MAssistantWork::GetStatus() const
{
    if (!Waits.IsEmpty() || !Ids.IsValidIndex(Next))
    {
        return Waits;
    }
    return FString::Format("Command {} of {}: {}", Next + 1, Ids.Num(), Ids[Next]);
}

double MAssistantWork::GetSeconds() const
{
    return LSystemLibrary::GetSecondsSince(StartedAt);
}

FString MAssistantWork::GetReasonToWait(bool bLoading, bool bDragging) const
{
    // A drag goes on, whatever it loads and keeps open, until an edit comes
    const FCommandDesc* const Command = Commands.FindCommand(Ids[Next]);
    if (bDragging && (Command == nullptr || !Command->bUndoable))
    {
        return {};
    }
    if (bLoading)
    {
        return "The scene still loads";
    }
    const ICommandHistory* const History = Command != nullptr ? FindHistory(Next) : nullptr;
    return Call.bChanges && History != nullptr && History->IsOpen() ? FString("The person still changes something") : FString();
}

TResult<void> MAssistantWork::RunNext()
{
    const FCommandDesc* const Command = Commands.FindCommand(Ids[Next]);
    if (Command != nullptr && Command->bUndoable && Commands.GetHistory() != nullptr)
    {
        return RunEdits();
    }
    ENGINE_RETURN_IF_ERROR(RunCommand(Next));
    Next += Later ? 0 : 1;
    return {};
}

TResult<void> MAssistantWork::RunEdits()
{
    const int32 First = Next;
    const int32 Kept = Answers.Num();
    const FString Name = Title.IsEmpty() ? Commands.FindCommand(Ids[First])->Title : Title;

    // One step in each history that they change: that of the scene, and those of open assets
    TArray<ICommandHistory*> Histories;
    while (Next < Items.Num())
    {
        const FCommandDesc* const Command = Commands.FindCommand(Ids[Next]);
        if (Command == nullptr || !(Command->bUndoable || Command->bReadsOnly))
        {
            break;
        }
        if (ICommandHistory* const History = Command->bUndoable ? FindHistory(Next) : nullptr; History != nullptr && !Histories.Contains(History))
        {
            Histories.Add(History);
            History->Begin(Name, EChangeSource::Assistant);
        }
        if (const TResult<void> Done = RunCommand(Next); Done.IsError())
        {
            TResult<void> Back;
            for (ICommandHistory* const History : Histories)
            {
                const TResult<void> Canceled = History->Cancel();
                Back = Back.IsOk() ? Canceled : Back;
            }
            for (int32 Index = First; Index < Next; ++Index)
            {
                Call.Steps[Index].State = EAssistantStep::TakenBack;
            }
            Answers.SetNum(Kept);
            if (Back.IsError())
            {
                return MakeError("{} Not everything before it could be taken back: {}", Done.GetError().Message, Back.GetError().Message);
            }
            return Next == First ? Done
                                 : TResult<void>(MakeError("{} The {} before it {} taken back.", Done.GetError().Message,
                                       FString::FormatCount(Next - First, "command", "commands"), Next - First == 1 ? "was" : "were"));
        }

        // An undo step does not stay open over several frames
        if (Later)
        {
            break;
        }
        ++Next;
    }
    for (ICommandHistory* const History : Histories)
    {
        History->End();
    }
    return {};
}

ICommandHistory* MAssistantWork::FindHistory(int32 Index) const
{
    const FCommandDesc& Command = *Commands.FindCommand(Ids[Index]);
    const TResult<FCommandArguments> Inputs = LAssistantCallsLibrary::ReadInputs(Command, Items[Index]);
    return Commands.FindHistory(Command, Inputs.IsOk() ? *Inputs : FCommandArguments());
}

TResult<void> MAssistantWork::RunCommand(int32 Index)
{
    const FString& Id = Ids[Index];
    const FCommandDesc* const Command = Commands.FindCommand(Id);
    Call.Steps[Index].State = EAssistantStep::Failed;
    if (Command == nullptr)
    {
        return MakeError("{} failed: the command is no longer there.", Id);
    }
    const TResult<FCommandArguments> Inputs = LAssistantCallsLibrary::ReadInputs(*Command, Items[Index]);
    TResult<FCommandResult> Result = Inputs.IsOk() ? Commands.Run(Id, *Inputs, EChangeSource::Assistant) : TResult<FCommandResult>(Inputs.GetError());
    if (Result.IsOk() && Result->Later)
    {
        Call.Steps[Index].State = EAssistantStep::Waiting;
        Later = MoveTemp(Result->Later);
        return {};
    }
    return AddAnswer(Index, MoveTemp(Result));
}

TResult<void> MAssistantWork::AddAnswer(int32 Index, TResult<FCommandResult> Result)
{
    const FString& Id = Ids[Index];
    if (Result.IsOk() && !Result->Picture.IsEmpty() && Call.Pictures.Num() == MaxPictures)
    {
        Result = MakeError("one request gets at most {} pictures.", MaxPictures);
    }
    if (Result.IsError())
    {
        Call.Steps[Index].State = EAssistantStep::Failed;
        return MakeError("{} failed: {}", Id, Result.GetError().Message);
    }
    Call.Steps[Index].State = EAssistantStep::Done;
    if (!Result->Picture.IsEmpty())
    {
        Call.Pictures.Add(LBase64Library::Encode(Result->Picture));
    }

    // With several commands, each answer tells whose it is
    const FString Text = LAssistantCallsLibrary::GetText(*Result);
    Answers.Add(Items.Num() > 1 ? FString::Format("## {}\n{}", Id, Text) : Text);
    return {};
}

void MAssistantWork::Finish(const TResult<void>& Problem)
{
    bDone = true;
    Call.Seconds = GetSeconds();
    Call.bWorked = Problem.IsOk();
    Call.Answer = FString::Join(Answers, "\n\n");
    if (Problem.IsError())
    {
        const int32 Left = Items.Num() - Next - 1;
        Call.Answer += Call.Answer.IsEmpty() ? FString() : FString("\n\n");
        Call.Answer += Problem.GetError().Message;
        Call.Answer += Left > 0 ? FString::Format(" The {} after it did not run.", FString::FormatCount(Left, "command", "commands")) : FString();
    }
    if (Call.Answer.Len() > MaxAnswer)
    {
        // Not in the middle of a line, which could be the middle of a character. What went wrong stands at the end, so it stays
        const int32 End = Call.Answer.Left(MaxAnswer).FindLast("\n");
        Call.Answer = FString::Format("{}\n\nThe answer was cut here, because it is too long. Ask for less: search, or fewer rows with first and count.{}{}",
            Call.Answer.Left(End > 0 ? End : 0), Problem.IsError() ? "\n\n" : "", Problem.IsError() ? Problem.GetError().Message.View() : FStringView());
    }
}
