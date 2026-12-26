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
