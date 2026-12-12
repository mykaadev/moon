#include "ProjectBuild/MProjectBuildTask.h"

#include <doctest/doctest.h>

TEST_CASE("Build output is taken in whole lines")
{
    FString Log = "first\nsec";
    int32 Taken = 0;
    TArray<FString> Lines = MProjectBuildTask::TakeWholeLines(Log, Taken);
    REQUIRE(Lines.Num() == 1);
    CHECK(Lines[0] == "first");

    // The half line waits until its line break comes
    CHECK(MProjectBuildTask::TakeWholeLines(Log, Taken).IsEmpty());
    Log.Append("ond\nthird\n");
    Lines = MProjectBuildTask::TakeWholeLines(Log, Taken);
    REQUIRE(Lines.Num() == 2);
    CHECK(Lines[0] == "second");
    CHECK(Lines[1] == "third");
    CHECK(MProjectBuildTask::TakeWholeLines(Log, Taken).IsEmpty());
}

TEST_CASE("Trimming the build output keeps the next lines whole")
{
    // Only taken text is dropped: the untaken lines stay as they were
    FString Log = "aaaa\nbb\ncc\n";
    int32 Taken = 5;
    MProjectBuildTask::TrimLog(Log, Taken, 8);
    CHECK(Log == "a\nbb\ncc\n");
    CHECK(Taken == 2);
    TArray<FString> Lines = MProjectBuildTask::TakeWholeLines(Log, Taken);
    REQUIRE(Lines.Num() == 2);
    CHECK(Lines[0] == "bb");
    CHECK(Lines[1] == "cc");

    // Untaken text is dropped: the cut line is skipped, never read as a fragment
    Taken = 0;
    Log = "one\ntwo\nthree\n";
    MProjectBuildTask::TrimLog(Log, Taken, 9);
    CHECK(Log == "wo\nthree\n");
    Lines = MProjectBuildTask::TakeWholeLines(Log, Taken);
    REQUIRE(Lines.Num() == 1);
    CHECK(Lines[0] == "three");

    // A cut right after a line break leaves whole lines
    Log = "one\ntwo\nthree\n";
    Taken = 0;
    MProjectBuildTask::TrimLog(Log, Taken, 10);
    CHECK(Log == "two\nthree\n");
    CHECK(Taken == 0);

    // A log that fits is left alone
    MProjectBuildTask::TrimLog(Log, Taken, 100);
    CHECK(Log == "two\nthree\n");
}

TEST_CASE("The import after a build runs the project's command-line tool with no command")
{
    const TArray<FString> Arguments = MProjectBuildTask::GetImportArguments("/Projects/Space", "Space", "Development");
    REQUIRE(Arguments.Num() == 1);
    CHECK(Arguments[0].StartsWith("/Projects/Space/Binaries/Development/SpaceCLI"));
}
