#include "Application/Console/Objects/MConsole.h"
#include "Core/Settings/Registries/MSettingRegistry.h"

#include <doctest/doctest.h>

TEST_CASE("The console runs a line and says what it printed, whether it failed, and what it gives at the end")
{
    MSettingRegistry Settings;
    MConsole Console(Settings);
    FConsoleCommandDesc Give;
    Give.Name = "give ore";
    Give.Run = [](MConsole& To, TArrayView<const FString> Words)
    {
        To.Print(FString::Format("Gave {}.", Words.IsEmpty() ? FString("one") : Words[0]));
        if (!Words.IsEmpty() && Words[0] == "none")
        {
            To.Print("There is nothing to give.", EConsoleTone::Error);
        }
    };
    Console.RegisterCommand(MoveTemp(Give));
    int32 Left = 2;
    FConsoleCommandDesc Dig;
    Dig.Name = "dig";
    Dig.Run = [&Left](MConsole& To, TArrayView<const FString>)
    {
        FCommandResult Result;
        Result.Later = [&Left]() -> TOptional<TResult<FCommandResult>>
        {
            --Left;
            return Left > 0 ? TOptional<TResult<FCommandResult>>() : TOptional<TResult<FCommandResult>>(TResult<FCommandResult>(FCommandResult("Found iron.")));
        };
        To.Print("Digging.");
        To.Follow(Result);
    };
    Console.RegisterCommand(MoveTemp(Dig));

    const TResult<FCommandResult> Gave = Console.Run(" give ore 5 ");
    REQUIRE(Gave.IsOk());
    CHECK(Gave->Message == "Gave 5.");
    CHECK_FALSE(static_cast<bool>(Gave->Later));
    const TResult<FCommandResult> Failed = Console.Run("give ore none");
    REQUIRE(Failed.IsError());
    CHECK(Failed.GetError().Message.Contains("There is nothing to give."));
    CHECK(Console.Run("mine").IsError());
    CHECK(Console.Run("  ").IsError());
    CHECK(Console.Run("clear").IsOk());

    // Who runs the line waits for it, not the console
    TResult<FCommandResult> Digs = Console.Run("dig");
    REQUIRE(Digs.IsOk());
    CHECK_FALSE(Console.IsFollowing());
    REQUIRE(static_cast<bool>(Digs->Later));
    CHECK_FALSE(Digs->Later().IsSet());
    const TOptional<TResult<FCommandResult>> Ended = Digs->Later();
    REQUIRE(Ended.IsSet());
    REQUIRE((*Ended).IsOk());
    CHECK((*(*Ended)).Message == "Digging.\nFound iron.");

    // Only what a person typed comes back with the arrow keys
    CHECK(Console.GetHistory().IsEmpty());
}
