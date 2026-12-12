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
        Registries.GetRegistry<MCommands>().Register({
            .Id = "test.ping",
            .Title = "Ping",
            .Category = "Test",
            .Description = "Answers.",
            .Run = [](const MCommandArguments& /*Arguments*/) -> TResult<FCommandResult>
        {
            return FCommandResult{.Message = "Pong."};
        },
        });
    }
};

TEST_CASE("An undoable command runs inside a change of the history, which records its line")
{
    MTestCommandHistory History;
    MCommands Commands(History);
    Commands.Register({
        .Id = "test.rename",
        .Title = "Rename",
        .Category = "Test",
        .Description = "Renames.",
        .Inputs = {{.Name = "name", .Type = "text", .bRequired = true}},
        .bUndoable = true,
        .Run = [](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        return FCommandResult{.Message = *Arguments.FindArgument("name")};
    },
    });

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
    Commands.Register({
        .Id = "test.late",
        .Title = "Late",
        .Category = "Test",
        .Description = "Added by a tool.",
        .Run = [](const MCommandArguments& /*Arguments*/) -> TResult<FCommandResult>
    {
        return FCommandResult{};
    },
    });
    CHECK(Commands.FindCommand("test.late") != nullptr);
}

TEST_CASE("Command ids compare as names, and a removed command leaves the others found")
{
    MCommands Commands;
    for (const char* Id : {"test.first", "test.second", "test.third"})
    {
        Commands.Register({
            .Id = Id,
            .Title = Id,
            .Category = "Test",
            .Description = "A test command.",
            .Run = [](const MCommandArguments& /*Arguments*/) -> TResult<FCommandResult>
        {
            return FCommandResult{};
        },
        });
    }
    CHECK(Commands.FindCommand("Test.Second") == &Commands.GetCommands()[1]);

    Commands.Unregister("TEST.FIRST");
    CHECK(Commands.FindCommand("test.first") == nullptr);
    REQUIRE(Commands.FindCommand("test.third") != nullptr);
    CHECK(Commands.FindCommand("test.third")->Id == "test.third");
    CHECK(Commands.SetShortcut("test.second", "Ctrl D"));
    CHECK(Commands.GetCommands()[0].Shortcut == "Ctrl D");
}
