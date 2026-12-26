#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Interfaces/ICommandHistory.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Json/Libraries/LJsonReaderLibrary.h"
#include "McpEditor/Assistants/Libraries/LAssistantAccessLibrary.h"
#include "McpEditor/Assistants/Libraries/LAssistantCallsLibrary.h"
#include "McpEditor/Assistants/Libraries/LAssistantSetupLibrary.h"
#include "McpEditor/Assistants/Libraries/LAssistantUndoLibrary.h"
#include "McpEditor/Assistants/Objects/MAssistantHost.h"
#include "McpEditor/Assistants/Objects/MAssistantWork.h"
#include "Platform/Objects/MLocalPipe.h"
#include "World/Registries/MComponentRegistry.h"

#include <doctest/doctest.h>

// An undo history that counts, and that takes back by itself when it is told to cancel
class MTestAssistantHistory final : public ICommandHistory
{
public: // Functions
    void Begin(FStringView Title, EChangeSource /*Source*/) override
    {
        if (Depth++ == 0)
        {
            Before = Value;
            Titles.Add(FString(Title));
        }
    }

    void AddCommand(FStringView /*Line*/) override {}

    void End() override { --Depth; }

    TResult<void> Cancel() override
    {
        Value = Before;
        --Depth;
        Titles.RemoveAt(Titles.Num() - 1);
        return {};
    }

    bool IsOpen() const override { return Depth > 0; }

    /** What the edits change */
    int32 Value = 0;

    /** The value when the open change began */
    int32 Before = 0;

    /** How many Begin have no End yet */
    int32 Depth = 0;

    /** The titles of the changes that are kept */
    TArray<FString> Titles;
};

// Commands with one that lists numbers, one that repeats a text and one that changes something
class MTestAssistantCommands final
{
public: // Functions
    /** Constructor */
    MTestAssistantCommands()
    {
        FCommandDesc List("number.list", "List Numbers");
        List.Category = "Number";
        List.Description = "Lists numbers.";
        List.bReadsOnly = true;
        List.bAnswersList = true;
        List.Run = [](const FCommandArguments&)
        {
            FCommandResult Result;
            FCommandTable& Table = Result.Table.Emplace();
            Table.Columns = {"Number", "Double"};
            for (int32 Index = 1; Index <= 80; ++Index)
            {
                Table.Rows.Add({FString::Format("{}", Index), FString::Format("{}", Index * 2)});
            }
            return Result;
        };
        Commands.Register(MoveTemp(List));

        FCommandDesc Say("text.say", "Say");
        Say.Category = "Text";
        Say.Description = "Repeats a text.";
        Say.Inputs = {FCommandInput::MakeRequired("text", "text", "What to say")};
        Say.bReadsOnly = true;
        Say.Run = [](const FCommandArguments& Arguments)
        {
            return FCommandResult(Arguments.GetArgument("text"));
        };
        Commands.Register(MoveTemp(Say));

        FCommandDesc Break("number.break", "Break");
        Break.Category = "Number";
        Break.Description = "Changes a number.";
        Break.Run = [this](const FCommandArguments&)
        {
            bBroken = true;
            return FCommandResult("Broken.");
        };
        Commands.Register(MoveTemp(Break));

        FCommandDesc Add("number.add", "Add");
        Add.Category = "Number";
        Add.Description = "Adds to the number that an undo takes back.";
        Add.Inputs = {FCommandInput::MakeRequired("by", "number", "How much")};
        Add.bUndoable = true;
        Add.Run = [this](const FCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            const int32 By = Arguments.GetArgument("by").ToInt32().GetValue();
            History.Value += By;
            return By < 0 ? TResult<FCommandResult>(MakeError("Only up.")) : FCommandResult(FString::Format("{}", History.Value));
        };
        Commands.Register(MoveTemp(Add));

        FCommandDesc Wait("test.wait", "Wait");
        Wait.Category = "Test";
        Wait.Description = "Waits some frames, then has a picture.";
        Wait.Inputs = {FCommandInput::MakeRequired("frames", "number", "How many; 13 fails")};
        Wait.bReadsOnly = true;
        Wait.Run = [](const FCommandArguments& Arguments)
        {
            const int32 Asked = Arguments.GetArgument("frames").ToInt32().GetValue();
            FCommandResult Result;
            Result.Later = [Asked, Left = Asked]() mutable -> TOptional<TResult<FCommandResult>>
            {
                if (--Left > 0)
                {
                    return {};
                }
                FCommandResult End(FString::Format("Waited {}.", Asked));
                End.Picture = {'f', 'o', 'o'};
                return Asked == 13 ? TResult<FCommandResult>(MakeError("Unlucky.")) : TResult<FCommandResult>(MoveTemp(End));
            };
            return Result;
        };
        Commands.Register(MoveTemp(Wait));
        Commands.SetHistory(History);
    }

    /** What an AI program gets for Request while it may do what Access says. Frames is how many frames it takes */
    [[nodiscard]] FAssistantCall Ask(FStringView Request, EAssistantAccess Access = EAssistantAccess::Read)
    {
        MAssistantWork Work(Commands, Access, Request);
        for (Frames = 1; !Work.Update(false, false); ++Frames)
        {
            REQUIRE(Frames < 100);
        }
        return Work.GetCall();
    }

    /** The undo history */
    MTestAssistantHistory History;

    /** The registry */
    MCommandRegistry Commands;

    /** How many frames the last request took */
    int32 Frames = 0;

    /** Whether the command that changes something ran */
    bool bBroken = false;
};

TEST_CASE("An AI program reads lists in parts, and texts as they are")
{
    MTestAssistantCommands Test;
    const FAssistantCall List = Test.Ask(R"({"client":"Probe","tool":"read","inputs":{"commands":[{"id":"number.list"}]}})");
    CHECK(List.bWorked);
    CHECK(List.Client == "Probe");
    CHECK(List.Request == "number.list");
    CHECK(List.Answer.StartsWith("Rows 1 to 50 of 80.\nNumber\tDouble\n1\t2\n"));
    CHECK(List.Answer.EndsWith("\n50\t100"));
    CHECK(Test.Ask(R"({"tool":"read","inputs":{"commands":[{"id":"number.list","inputs":{"first":80,"count":5}}]}})").Answer.EndsWith("\n80\t160"));

    // Quotes, spaces and dashes in a value reach the command unchanged
    const FAssistantCall Two = Test.Ask(R"({"tool":"read","inputs":{"commands":[{"id":"text.say","inputs":{"text":"a \"b\" --c=d"}},{"id":"text.say","inputs":{"text":[1,2]}}]}})");
    CHECK(Two.Answer == "## text.say\na \"b\" --c=d\n\n## text.say\n[1,2]");
    const TResult<FJsonValue> Reply = LJsonReaderLibrary::Read(LAssistantCallsLibrary::GetReply(Two));
    REQUIRE(Reply.IsOk());
    CHECK(Reply->FindText("text") == Two.Answer);
    CHECK(Reply->Find("ok")->Text == "true");
}

TEST_CASE("An AI program that may read cannot run a command that changes something")
{
    MTestAssistantCommands Test;
    const FAssistantCall Call = Test.Ask(R"({"tool":"read","inputs":{"commands":[{"id":"text.say","inputs":{"text":"first"}},{"id":"number.break"},{"id":"number.list"}]}})");
    CHECK_FALSE(Call.bWorked);
    CHECK_FALSE(Test.bBroken);
    CHECK(Call.Answer.StartsWith("Nothing ran: number.break can change something, and the person allows only reading."));
    const FStringView Change = R"({"tool":"change","inputs":{"commands":[{"id":"number.break"}]}})";
    CHECK_FALSE(Test.Ask(Change).bWorked);
    CHECK_FALSE(Test.Ask(R"({"tool":"read","inputs":{"commands":[{"id":"number.break"}]}})", EAssistantAccess::Full).bWorked);
    CHECK_FALSE(Test.bBroken);
    CHECK(Test.Ask(Change, EAssistantAccess::Full).bWorked);
    CHECK(Test.bBroken);
    CHECK_FALSE(Test.Ask(R"({"tool":"read","inputs":{"commands":[{"id":"number.list"}]}})", EAssistantAccess::Off).bWorked);
}

TEST_CASE("An AI program finds commands by words, by id and by group")
{
    MTestAssistantCommands Test;
    CHECK(Test.Ask(R"({"tool":"find_commands","inputs":{}})").Answer.Contains("Number: 3 commands"));
    const FString Found = Test.Ask(R"({"tool":"find_commands","inputs":{"search":"number"}})").Answer;
    CHECK(Found.Contains("number.list"));
    CHECK(Found.Contains("(changes): Changes a number."));
    CHECK_FALSE(Found.Contains("text.say"));
    const FString Help = Test.Ask(R"({"tool":"find_commands","inputs":{"id":"text.say"}})").Answer;
    CHECK(Help.Contains("- text (text, required): What to say"));
    CHECK_FALSE(Test.Ask(R"({"tool":"find_commands","inputs":{"search":"moonrock"}})").bWorked);
}

TEST_CASE("A request that makes no sense gets an answer that tells why")
{
    MTestAssistantCommands Test;
    for (const char* Request : {"", "{", "[]", R"({"tool":"fly"})", R"({"tool":"read"})", R"({"tool":"read","inputs":{"commands":"x"}})",
             R"({"tool":"read","inputs":{"commands":[{}]}})", R"({"tool":"read","inputs":{"commands":[{"id":"number.list","inputs":[1]}]}})",
             R"({"tool":"read","inputs":{"commands":[{"id":"number.list","inputs":{"color":"red"}}]}})"})
    {
        CAPTURE(Request);
        const FAssistantCall Call = Test.Ask(Request);
        CHECK_FALSE(Call.bWorked);
        CHECK_FALSE(Call.Answer.IsEmpty());
    }
}

TEST_CASE("Edits that an AI program sends together are one undo step, and all of them or none")
{
    MTestAssistantCommands Test;
    const FAssistantCall Good = Test.Ask(R"({"tool":"change","inputs":{"title":"Count Up","commands":[{"id":"number.add","inputs":{"by":1}},{"id":"text.say","inputs":{"text":"between"}},{"id":"number.add","inputs":{"by":2}}]}})", EAssistantAccess::Full);
    CHECK(Good.bWorked);
    CHECK(Good.Answer == "## number.add\n1\n\n## text.say\nbetween\n\n## number.add\n3");
    CHECK(Test.History.Titles == TArray<FString>({"Count Up"}));
    CHECK(Test.Frames == 1);
    CHECK(Good.Request == "Count Up");
    CHECK(Good.bChanges);
    REQUIRE(Good.Steps.Num() == 3);
    CHECK(Good.Steps[2].Line == "number.add --by=2");
    CHECK(Good.Steps[2].State == EAssistantStep::Done);

    const FAssistantCall Bad = Test.Ask(R"({"tool":"change","inputs":{"commands":[{"id":"number.add","inputs":{"by":5}},{"id":"number.add","inputs":{"by":-1}},{"id":"number.add","inputs":{"by":1}}]}})", EAssistantAccess::Full);
    CHECK_FALSE(Bad.bWorked);
    CHECK(Bad.Answer == "number.add failed: Only up. The 1 command before it was taken back. The 1 command after it did not run.");
    REQUIRE(Bad.Steps.Num() == 3);
    CHECK(Bad.Steps[0].State == EAssistantStep::TakenBack);
    CHECK(Bad.Steps[1].State == EAssistantStep::Failed);
    CHECK(Bad.Steps[2].State == EAssistantStep::Waiting);
    CHECK(Test.History.Value == 3);
    CHECK_FALSE(Test.History.IsOpen());
    CHECK(Test.History.Titles.Num() == 1);

    // A command that is no edit ends the step before it and has a frame of its own
    const FAssistantCall Mixed = Test.Ask(R"({"tool":"change","inputs":{"commands":[{"id":"number.add","inputs":{"by":1}},{"id":"number.break"},{"id":"number.add","inputs":{"by":-1}}]}})", EAssistantAccess::Full);
    CHECK_FALSE(Mixed.bWorked);
    CHECK(Test.bBroken);
    CHECK(Test.Frames == 3);
    CHECK(Test.History.Value == 4);
    CHECK(Test.History.Titles == TArray<FString>({"Count Up", "Add"}));
}

TEST_CASE("An AI program waits while the scene loads and while the person changes something")
{
    MTestAssistantCommands Test;
    MAssistantWork Work(Test.Commands, EAssistantAccess::Full, R"({"tool":"change","inputs":{"commands":[{"id":"number.add","inputs":{"by":1}}]}})");
    CHECK_FALSE(Work.Update(true, false));
    CHECK(Work.GetStatus() == "The scene still loads");
    Test.History.Begin("Drag", EChangeSource::Editor);
    CHECK_FALSE(Work.Update(false, false));
    CHECK(Work.GetStatus() == "The person still changes something");
    CHECK(Test.History.Value == 0);
    Test.History.End();
    CHECK(Work.Update(false, false));
    CHECK(Test.History.Value == 1);
}

TEST_CASE("A person stops what an AI program does, and the commands that are left do not run")
{
    MTestAssistantCommands Test;
    MAssistantWork Work(Test.Commands, EAssistantAccess::Full, R"({"tool":"change","inputs":{"commands":[{"id":"number.break"},{"id":"number.add","inputs":{"by":1}}]}})");
    CHECK_FALSE(Work.Update(false, false));
    CHECK(Work.GetStatus() == "Command 2 of 2: number.add");
    Work.Stop("The person stopped this.");
    CHECK(Work.Update(false, false));
    CHECK(Test.History.Value == 0);
    CHECK_FALSE(Work.GetCall().bWorked);
    CHECK(Work.GetCall().bStopped);
    CHECK(Work.GetCall().Answer.EndsWith("The person stopped this. number.add did not run."));
}

TEST_CASE("A command that goes on holds the next ones back, and its picture goes with the answer")
{
    MTestAssistantCommands Test;
    const FAssistantCall Read = Test.Ask(
        R"({"tool":"read","inputs":{"commands":[{"id":"test.wait","inputs":{"frames":"5"}},{"id":"text.say","inputs":{"text":"After."}}]}})");
    CHECK(Read.bWorked);
    CHECK(Test.Frames == 6);
    CHECK(Read.Answer.Contains("Waited 5."));
    CHECK(Read.Answer.Contains("After."));
    CHECK(LJsonReaderLibrary::Read(LAssistantCallsLibrary::GetReply(Read))->Find("pictures")->Items[0].Text == "Zm9v");
    CHECK(LAssistantCallsLibrary::GetReply(Test.Ask(R"({"tool":"read","inputs":{"commands":[{"id":"number.list"}]}})")).Contains("pictures") == false);

    // What fails late stops the rest too, and the edits before a wait are a step of their own
    const FAssistantCall Bad = Test.Ask(
        R"({"tool":"change","inputs":{"title":"Try","commands":[{"id":"number.add","inputs":{"by":"3"}},{"id":"test.wait","inputs":{"frames":"13"}},{"id":"number.add","inputs":{"by":"4"}}]}})",
        EAssistantAccess::Full);
    CHECK_FALSE(Bad.bWorked);
    CHECK(Bad.Answer.Contains("Unlucky."));
    CHECK(Test.History.Value == 3);
    CHECK_FALSE(Test.History.IsOpen());
}

TEST_CASE("A person stops a command that goes on")
{
    MTestAssistantCommands Test;
    MAssistantWork Work(Test.Commands, EAssistantAccess::Read, R"({"tool":"read","inputs":{"commands":[{"id":"test.wait","inputs":{"frames":"1000"}}]}})");
    CHECK_FALSE(Work.Update(false, false));
    CHECK_FALSE(Work.Update(false, false));
    CHECK(Work.GetStatus().Contains("test.wait"));
    Work.Stop("Stopped.");
    CHECK(Work.Update(false, false));
    CHECK_FALSE(Work.GetCall().bWorked);
}

TEST_CASE("What a request changed can be undone while it is the newest change")
{
    const MComponentRegistry Types;
    const TUniquePtr<MWorld> World = MWorld::Create(&Types);
    MTransactions History(*World, Types);
    TArray<double> Times;
    const auto Change = [&World, &History, &Times](EChangeSource Source)
    {
        History.Begin("Make", Source);
        History.Created(World->CreateEntity("Made"));
        History.End();
        Times.Add(History.GetInfo(History.GetDoneCount() - 1).Time);
    };
    CHECK_FALSE(LAssistantUndoLibrary::FindLastChange(History).IsSet());
    Change(EChangeSource::Assistant);
    CHECK(LAssistantUndoLibrary::FindLastChange(History).IsSet());
    Change(EChangeSource::Assistant);
    CHECK(LAssistantUndoLibrary::GetState(History, Times) == EAssistantUndo::Ready);
    CHECK(LAssistantUndoLibrary::GetState(History, {}) == EAssistantUndo::Nothing);

    // The person changes something after it
    const TArray<double> Both = Times;
    Change(EChangeSource::Editor);
    CHECK_FALSE(LAssistantUndoLibrary::FindLastChange(History).IsSet());
    CHECK(LAssistantUndoLibrary::GetState(History, Both) == EAssistantUndo::Covered);
    REQUIRE(History.Undo().IsOk());
    CHECK(LAssistantUndoLibrary::GetState(History, Both) == EAssistantUndo::Ready);
    REQUIRE(History.Undo().IsOk());
    REQUIRE(History.Undo().IsOk());
    CHECK(LAssistantUndoLibrary::GetState(History, Both) == EAssistantUndo::Nothing);
}

TEST_CASE("The editor answers over its pipe, one program after the other, and Off closes it at once")
{
    const FString Folder = FString::Format("C:/Nowhere/{}/Content", FGuid::NewGuid());
    MAssistantHost Host(Folder);
    const auto Look = [](MAssistantHost& Side)
    {
        Side.Update(true);
        if (const TOptional<FString> Request = Side.TakeRequest())
        {
            Side.Answer(FString::Format("got {}", Request.GetValue()));
        }
    };
    Look(Host);
    REQUIRE(Host.IsOpen());
    const FString Name = MLocalPipe::MakeName("assistant", Folder);
    for (int32 Round = 0; Round < 3; ++Round)
    {
        CAPTURE(Round);
        TResult<TUniquePtr<MLocalPipe>> Client = MLocalPipe::Connect(Name);
        REQUIRE(Client.IsOk());
        CHECK(MLocalPipe::Connect(Name).IsError());
        (*Client)->WriteLine(FString::Format("{}", Round));
        TArray<FString> Lines;
        for (int32 Turn = 0; Turn < 10; ++Turn)
        {
            (void)(*Client)->Update();
            Look(Host);
            while (const TOptional<FString> Line = (*Client)->ReadLine())
            {
                Lines.Add(Line.GetValue());
            }
        }
        CHECK(Lines == TArray<FString>({"", FString::Format("got {}", Round)}));
        *Client = TUniquePtr<MLocalPipe>();
        Look(Host);
        Look(Host);
    }

    // A program that leaves before its answer is forgotten, so what it asked for can stop
    {
        TResult<TUniquePtr<MLocalPipe>> Client = MLocalPipe::Connect(Name);
        REQUIRE(Client.IsOk());
        (*Client)->WriteLine("bye");
        (void)(*Client)->Update();
        Host.Update(true);
        CHECK(Host.TakeRequest().IsSet());
        CHECK(Host.IsWaiting());
    }
    Host.Update(true);
    CHECK_FALSE(Host.IsWaiting());

    // What a program asked for that gave up before the editor looked is not done
    {
        TResult<TUniquePtr<MLocalPipe>> Client = MLocalPipe::Connect(Name);
        REQUIRE(Client.IsOk());
        (*Client)->WriteLine("too late");
        (void)(*Client)->Update();
    }
    Host.Update(true);
    CHECK_FALSE(Host.TakeRequest().IsSet());
    CHECK_FALSE(Host.IsWaiting());
    MAssistantHost Second(Folder);
    Look(Second);
    CHECK_FALSE(Second.IsOpen());
    CHECK_FALSE(Second.GetProblem().IsEmpty());
    Host.Update(false);
    CHECK_FALSE(Host.IsOpen());
    CHECK_FALSE(MLocalPipe::Exists(Name));
}

TEST_CASE("The setup names the tool beside the editor")
{
    CHECK(LAssistantSetupLibrary::GetProgram("C:/Game/Binaries/Development/SandboxEditor.exe").Contains("C:/Game/Binaries/Development/SandboxCLI"));
    CHECK(LJsonReaderLibrary::Read(LAssistantSetupLibrary::GetJson("C:/Game/Content")).IsOk());
    CHECK(LAssistantAccessLibrary::Find("read").IsSet());
    CHECK_FALSE(LAssistantAccessLibrary::Find("everything").IsSet());
}
