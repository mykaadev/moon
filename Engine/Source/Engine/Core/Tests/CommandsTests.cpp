#include "Core/Commands/Interfaces/ICommandHistory.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"

#include <doctest/doctest.h>

// A history that writes down each call, in order
class MTestCommandHistory final : public ICommandHistory
{
public: // Functions
    void Begin(FStringView Title, EChangeSource Source) override
    {
        Calls.Add(FString::Format("begin {}", Title));
        Sources.Add(Source);
    }

    void AddCommand(FStringView Line) override { Calls.Add(FString::Format("line {}", Line)); }

    void End() override { Calls.Add("end"); }

    TResult<void> Cancel() override
    {
        Calls.Add("cancel");
        return {};
    }

    bool IsOpen() const override { return false; }

    /** The calls, in order */
    TArray<FString> Calls;

    /** Who made each change, in order */
    TArray<EChangeSource> Sources;
};

// A module that registers one command
class MTestCommandModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FCommandDesc Ping;
        Ping.Id = "test.ping";
        Ping.Title = "Ping";
        Ping.Category = "Test";
        Ping.Description = "Answers.";
        Ping.Run = [](const FCommandArguments& /*Arguments*/) -> TResult<FCommandResult>
        {
            FCommandResult Result;
            Result.Message = "Pong.";
            return Result;
        };
        Registries.GetRegistry<MCommandRegistry>().Register(Ping);
    }
};

TEST_CASE("An undoable command runs inside a change of the history, which records its line")
{
    MTestCommandHistory History;
    MCommandRegistry Commands(History);
    FCommandInput NameInput;
    NameInput.Name = "name";
    NameInput.Type = "text";
    NameInput.bRequired = true;
    FCommandDesc Rename;
    Rename.Id = "test.rename";
    Rename.Title = "Rename";
    Rename.Category = "Test";
    Rename.Description = "Renames.";
    Rename.Inputs = {NameInput};
    Rename.bUndoable = true;
    Rename.Run = [](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        FCommandResult Result;
        Result.Message = *Arguments.FindArgument("name");
        return Result;
    };
    Commands.Register(Rename);

    const TResult<FCommandResult> Result = Commands.RunLine("test.rename Hero", EChangeSource::Console);
    REQUIRE(Result.IsOk());
    CHECK(Result->Message == "Hero");
    CHECK_FALSE(Result->Entity.IsSet());
    REQUIRE(History.Calls.Num() == 3);
    CHECK(History.Calls[0] == "begin Rename");
    CHECK(History.Calls[1] == "line test.rename --name=Hero");
    CHECK(History.Calls[2] == "end");
    CHECK(Commands.GetRunCount() == 1);
}

TEST_CASE("The commands are a registry that modules fill in their Register")
{
    TArray<TUniquePtr<MModule>> Modules;
    Modules.Add(MakeUnique<MTestCommandModule>());
    MRegistries Registries;
    MModule::RegisterAll(Modules, Registries);

    const MCommandRegistry& Commands = Registries.GetRegistry<MCommandRegistry>();
    REQUIRE(Commands.FindCommand("test.ping") != nullptr);
    CHECK(Commands.GetHistory() == nullptr);
    CHECK(Registries.IsFrozen());
}

TEST_CASE("The tools still add their commands once the registries froze")
{
    TArray<TUniquePtr<MModule>> Modules;
    MRegistries Registries;
    MModule::RegisterAll(Modules, Registries);

    MCommandRegistry& Commands = Registries.GetRegistry<MCommandRegistry>();
    FCommandDesc Late;
    Late.Id = "test.late";
    Late.Title = "Late";
    Late.Category = "Test";
    Late.Description = "Added by a tool.";
    Late.Run = [](const FCommandArguments& /*Arguments*/) -> TResult<FCommandResult>
    {
        return FCommandResult();
    };
    Commands.Register(Late);
    CHECK(Commands.FindCommand("test.late") != nullptr);
}

TEST_CASE("Command ids compare as names, and a removed command leaves the others found")
{
    MCommandRegistry Commands;
    for (const char* Id : {"test.first", "test.second", "test.third"})
    {
        FCommandDesc Command;
        Command.Id = Id;
        Command.Title = Id;
        Command.Category = "Test";
        Command.Description = "A test command.";
        Command.Run = [](const FCommandArguments& /*Arguments*/) -> TResult<FCommandResult>
        {
            return FCommandResult();
        };
        Commands.Register(Command);
    }
    CHECK(Commands.FindCommand("Test.Second") == &Commands.GetCommands()[1]);

    Commands.Unregister("TEST.FIRST");
    CHECK(Commands.FindCommand("test.first") == nullptr);
    REQUIRE(Commands.FindCommand("test.third") != nullptr);
    CHECK(Commands.FindCommand("test.third")->Id == "test.third");
    CHECK(Commands.SetShortcut("test.second", "Ctrl D"));
    CHECK(Commands.GetCommands()[0].Shortcut == "Ctrl D");
}

TEST_CASE("A switch is on or off by its word, and any other word is an error that tells the usage")
{
    MCommandRegistry Commands;
    FCommandDesc Delete;
    Delete.Id = "test.delete";
    Delete.Title = "Delete";
    Delete.Category = "Test";
    Delete.Description = "Tells whether it is forced.";
    Delete.Inputs = {FCommandInput::MakeRequired("name", "text", ""), FCommandInput::MakeOptional("force", "bool", "")};
    Delete.Run = [](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        return FCommandResult(Arguments.IsOn("force") ? "forced" : "careful");
    };
    Commands.Register(Delete);

    const auto Run = [&Commands](FStringView Line)
    {
        const TResult<FCommandResult> Result = Commands.RunLine(Line, EChangeSource::Console);
        return Result.IsOk() ? Result->Message : Result.GetError().Message;
    };
    for (const char* Line : {"test.delete Rock --force", "test.delete Rock --force=true", "test.delete Rock --force=YES"})
    {
        CAPTURE(Line);
        CHECK(Run(Line) == "forced");
    }
    for (const char* Line : {"test.delete Rock", "test.delete Rock --force=no", "test.delete Rock --force=0",
             "test.delete Rock --force=False"})
    {
        CAPTURE(Line);
        CHECK(Run(Line) == "careful");
    }
    CHECK(Run("test.delete Rock --force=maybe")
        == "--force must be true or false, not 'maybe'. Use: test.delete <name> [--force=<bool>]");

    // Words after a switch belong to its value
    CHECK(Run("test.delete --force Rock")
        == "--force must be true or false, not 'true Rock'. Use: test.delete <name> [--force=<bool>]");
}

TEST_CASE("A command that another command runs counts for whoever ran the outer one")
{
    MTestCommandHistory History;
    MCommandRegistry Commands;
    Commands.SetHistory(History);
    TArray<EChangeSource> Seen;
    FCommandDesc Inner("test.inner", "Inner");
    Inner.Category = "Test";
    Inner.Description = "Changes something.";
    Inner.bUndoable = true;
    Inner.Run = [&Commands, &Seen](const FCommandArguments&) -> TResult<FCommandResult>
    {
        Seen.Add(Commands.GetRunningSource().GetValue());
        return FCommandResult();
    };
    Commands.Register(MoveTemp(Inner));
    FCommandDesc Outer("test.outer", "Outer");
    Outer.Category = "Test";
    Outer.Description = "Runs the other one.";
    Outer.Run = [&Commands](const FCommandArguments&)
    {
        return Commands.Run("test.inner", FCommandArguments(), EChangeSource::Editor);
    };
    Commands.Register(MoveTemp(Outer));
    REQUIRE(Commands.Run("test.outer", FCommandArguments(), EChangeSource::Assistant).IsOk());
    REQUIRE(Commands.Run("test.inner", FCommandArguments(), EChangeSource::Console).IsOk());
    CHECK(Seen == TArray<EChangeSource>({EChangeSource::Assistant, EChangeSource::Console}));
    CHECK(History.Sources == Seen);
    CHECK_FALSE(Commands.GetRunningSource().IsSet());
}
