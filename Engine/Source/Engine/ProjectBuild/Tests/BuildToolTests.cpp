#include "Misc/Library/FSystem.h"
#include "ProjectBuild/MProjectBuildTask.h"

#include <doctest/doctest.h>

#if defined(_WIN32)
/** Runs the engine's own Build.bat with Arguments until it ends */
static TUniquePtr<MProjectBuildTask> RunBuildTool(TArrayView<const FString> Arguments)
{
    TResult<TUniquePtr<MProjectBuildTask>> Started = MProjectBuildTask::CreateTool(ENGINE_DIRECTORY, Arguments, "The build tool");
    REQUIRE(Started.IsOk());
    TUniquePtr<MProjectBuildTask> Task = Started.StealValue();
    const uint64 Start = FSystem::GetMonotonicNanoseconds();
    while (Task->IsBuilding() && FSystem::GetSecondsSince(Start) < 120.0)
    {
        FSystem::Sleep(0.02);
        Task->Update();
    }
    return Task;
}

TEST_CASE("The build tool finds nothing wrong with itself")
{
    const TArray<FString> Arguments = {FString("check")};
    const TUniquePtr<MProjectBuildTask> Task = RunBuildTool(Arguments);
    INFO(Task->GetLog());
    CHECK(Task->GetState() == EBuildState::Succeeded);
}
#endif
