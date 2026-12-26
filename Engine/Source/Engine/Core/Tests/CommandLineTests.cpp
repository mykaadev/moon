#include "Core/Misc/Types/FCommandLine.h"
#include "TestHelpers.h"

#include <doctest/doctest.h>

TEST_CASE("FCommandLine reads flags and values")
{
    const char* Arguments[] = {"SandboxGame", "-Verbose", "-ExitAfterFrames=60", "--Map=Main", "ignored"};
    const FCommandLine CommandLine = FCommandLine::Parse(5, Arguments);

    CHECK(CommandLine.HasFlag("Verbose"));
    CHECK(CommandLine.HasFlag("ExitAfterFrames"));
    CHECK(CommandLine.GetInt("ExitAfterFrames") == 60);
    CHECK(CommandLine.GetValue("Map") == "Main");

    CHECK_FALSE(CommandLine.HasFlag("SandboxGame")); // the program path is not an argument
    CHECK_FALSE(CommandLine.HasFlag("ignored"));     // no leading '-'
    CHECK(CommandLine.GetWords() == TArray<FString>{"ignored"});
    CHECK_FALSE(CommandLine.HasFlag("Missing"));
}

TEST_CASE("FCommandLine names are case-insensitive")
{
    const char* Arguments[] = {"Game", "-exitafterframes=5"};
    const FCommandLine CommandLine = FCommandLine::Parse(2, Arguments);

    CHECK(CommandLine.GetInt("ExitAfterFrames") == 5);
}

TEST_CASE("FCommandLine rejects values that are not what was asked for")
{
    const char* Arguments[] = {"Game", "-Frames=abc", "-Partial=12abc", "-Flag"};
    const FCommandLine CommandLine = FCommandLine::Parse(4, Arguments);

    CHECK_FALSE(CommandLine.GetInt("Frames").IsSet());
    CHECK_FALSE(CommandLine.GetInt("Partial").IsSet());
    CHECK_FALSE(CommandLine.GetValue("Flag").IsSet()); // a flag has no value
    CHECK(CommandLine.HasFlag("Flag"));
}

TEST_CASE("FCommandLine: a later argument overrides an earlier one")
{
    const char* Arguments[] = {"Game", "-Level=1", "-Level=2"};
    const FCommandLine CommandLine = FCommandLine::Parse(3, Arguments);

    CHECK(CommandLine.GetInt("Level") == 2);
}

TEST_CASE("FCommandLine: added arguments come after the given ones")
{
    const char* Arguments[] = {"Game", "-Seed=1"};
    FCommandLine CommandLine = FCommandLine::Parse(2, Arguments);
    CommandLine.AddArguments("  -Play  -Seed=7 Loose ");

    CHECK(CommandLine.HasFlag("Play"));
    CHECK(CommandLine.GetInt("Seed") == 7);
    CHECK_FALSE(CommandLine.HasFlag("Loose"));
}
