#include "Commands/MCommandHistory.h"
#include "Commands/MCommands.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

#include <doctest/doctest.h>

// A history that writes down each call, in order
class MTestCommandHistory final : public MCommandHistory
{
public: // Functions
    void Begin(FStringView Title, EChangeSource /*Source*/) override { Calls.Add(FString::Format("begin {}", Title)); }

    void AddCommand(FStringView Line) override { Calls.Add(FString::Format("line {}", Line)); }

    void End() override { Calls.Add("end"); }

    /** The calls, in order */
    TArray<FString> Calls;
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
        Ping.Run = [](const MCommandArguments& /*Arguments*/) -> TResult<FCommandResult>
        {
            FCommandResult Result;
            Result.Message = "Pong.";
            return Result;
        };
        Registries.GetRegistry<MCommands>().Register(Ping);
    }
};

TEST_CASE("An undoable command runs inside a change of the history, which records its line")
{
    MTestCommandHistory History;
    MCommands Commands(History);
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
    Rename.Run = [](const MCommandArguments& Arguments) -> TResult<FCommandResult>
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

    const MCommands& Commands = Registries.GetRegistry<MCommands>();
    REQUIRE(Commands.FindCommand("test.ping") != nullptr);
    CHECK(Commands.GetHistory() == nullptr);
    CHECK(Registries.IsFrozen());
}

TEST_CASE("The tools still add their commands once the registries froze")
{
    TArray<TUniquePtr<MModule>> Modules;
    MRegistries Registries;
    MModule::RegisterAll(Modules, Registries);

    MCommands& Commands = Registries.GetRegistry<MCommands>();
    FCommandDesc Late;
    Late.Id = "test.late";
    Late.Title = "Late";
    Late.Category = "Test";
    Late.Description = "Added by a tool.";
    Late.Run = [](const MCommandArguments& /*Arguments*/) -> TResult<FCommandResult>
    {
        return FCommandResult{};
    };
    Commands.Register(Late);
    CHECK(Commands.FindCommand("test.late") != nullptr);
}

TEST_CASE("Command ids compare as names, and a removed command leaves the others found")
{
    MCommands Commands;
    for (const char* Id : {"test.first", "test.second", "test.third"})
    {
        FCommandDesc Command;
        Command.Id = Id;
        Command.Title = Id;
        Command.Category = "Test";
        Command.Description = "A test command.";
        Command.Run = [](const MCommandArguments& /*Arguments*/) -> TResult<FCommandResult>
        {
            return FCommandResult{};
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
