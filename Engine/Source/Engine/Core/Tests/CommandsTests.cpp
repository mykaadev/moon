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

TEST_CASE("A command records into the history of what it changes, and one inside it into its own")
{
    MTestCommandHistory Scene;
    MTestCommandHistory Graph;
    MCommandRegistry Commands(Scene);
    Commands.SetHistoryFinder([&Graph](FStringView Changed) { return Changed == "Walk" ? &Graph : nullptr; });
    FCommandDesc Place("test.place", "Place");
    Place.bUndoable = true;
    Place.Run = [](const FCommandArguments&) { return FCommandResult(); };
    Commands.Register(Place);
    FCommandDesc Add("test.add", "Add");
    Add.Inputs = {FCommandInput::MakeRequired("graph", "asset", "The graph")};
    Add.ChangesInput = "graph";
    Add.bUndoable = true;
    Add.Run = [&Commands](const FCommandArguments&) { return Commands.RunLine("test.place", EChangeSource::Console); };
    Commands.Register(Add);

    REQUIRE(Commands.RunLine("test.add Walk", EChangeSource::Console).IsOk());
    CHECK(Graph.Calls == TArray<FString>({"begin Add", "line test.add --graph=Walk", "end"}));
    CHECK(Scene.Calls == TArray<FString>({"begin Place", "line test.place", "end"}));
    CHECK(Commands.GetHistory() == &Scene);

    // What has no history of its own is a change of the scene
    REQUIRE(Commands.RunLine("test.add Run", EChangeSource::Console).IsOk());
    CHECK(Graph.Calls.Num() == 3);
    CHECK(Scene.Calls.Num() == 9);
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
