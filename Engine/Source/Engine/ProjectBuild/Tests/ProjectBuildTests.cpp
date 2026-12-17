#include "ProjectBuild/MProjectBuildTask.h"
#include "Projects/Library/FProjects.h"

#include <doctest/doctest.h>

TEST_CASE("A game-only project build selects the executable target")
{
    const TArray<FString> Arguments = MProjectBuildTask::GetBuildArguments("Engine", "Projects/Sandbox", "Development", FProjects::GetGameTargetName("Sandbox"));
    REQUIRE(Arguments.Num() >= 2);
    CHECK(Arguments[Arguments.Num() - 2] == "--target");
    CHECK(Arguments.Last() == "SandboxGame");

    const TArray<FString> All = MProjectBuildTask::GetBuildArguments("Engine", "Projects/Sandbox", "Development");
    CHECK_FALSE(All.Contains("--target"));
}
