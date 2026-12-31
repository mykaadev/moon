#include "Application/Console/Objects/MConsole.h"
#include "Core/Settings/Registries/MSettingRegistry.h"

#include <doctest/doctest.h>

TEST_CASE("The console runs a line and gives what it said, whether it failed, and what it gives at the end")
{
    MSettingRegistry Settings;
    MCommandRegistry Commands;
    MConsole Console(Settings, Commands);
    FCommandDesc Give("give ore", "Give Ore");
    Give.Inputs = {FCommandInput::MakeOptional("count", "number", "How much")};
    Give.Run = [](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const FString Count = Arguments.GetArgumentOr("count", "1");
        return Count == "0" ? TResult<FCommandResult>(MakeError("There is nothing to give.")) : TResult<FCommandResult>(FCommandResult(FString::Format("Gave {}.", Count)));
    };
    Commands.Register(MoveTemp(Give));
    int32 Left = 2;
    FCommandDesc Dig("dig", "Dig");
    Dig.Run = [&Left](const FCommandArguments&)
    {
        FCommandResult Result("Digging.");
        Result.Later = [&Left]() -> TOptional<TResult<FCommandResult>>
        {
            --Left;
            return Left > 0 ? TOptional<TResult<FCommandResult>>() : TOptional<TResult<FCommandResult>>(TResult<FCommandResult>(FCommandResult("Found iron.")));
        };
        return Result;
    };
    Commands.Register(MoveTemp(Dig));

    // The id has two words, in any case, and what follows is its first input
    const TResult<FCommandResult> Gave = Console.Run(" Give ore 5 ");
    REQUIRE(Gave.IsOk());
    CHECK(Gave->Message == "Gave 5.");
    CHECK(Console.Run("give ore")->Message == "Gave 1.");
    CHECK(Console.Run("give ore 0").GetError().Message.Contains("There is nothing to give."));
    CHECK(Console.Run("give").IsError());
    CHECK(Console.Run("  ").IsError());
    CHECK(Console.Run("help")->Message.Contains("give ore"));

    // Who runs the line waits for it, and it is not among what a person typed
    TResult<FCommandResult> Digs = Console.Run("dig");
    REQUIRE(Digs.IsOk());
    CHECK_FALSE(Console.IsFollowing());
    CHECK_FALSE(Digs->Later().IsSet());
    CHECK((*(*Digs->Later())).Message == "Found iron.");
    CHECK(Console.GetHistory().IsEmpty());

    // The console waits for what was typed there, and prints all of it
    Left = 1;
    Console.Execute("dig");
    CHECK(Console.IsFollowing());
    Console.Update();
    CHECK_FALSE(Console.IsFollowing());
    CHECK(Console.GetLines().Last().Text == "Found iron.");
    CHECK(Console.GetHistory()[0] == "dig");
}
