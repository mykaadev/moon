#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/FGuid.h"
#include "Misc/Library/FSystem.h"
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

#if defined(_WIN32)
// An engine and a project in folders with spaces, whose Build.bat only prints what it gets
class MSpacedFolders final
{
public: // Functions
    /** Constructor. Writes the files */
    MSpacedFolders()
        : Root(FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("John Doe {}", FGuid::NewGuid())))
    {
        REQUIRE(FFileSystem::CreateDirectories(GetEngine()).IsOk());
        REQUIRE(FFileSystem::CreateDirectories(GetProject()).IsOk());
        REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(GetEngine(), "Build.bat"),
            "@echo off\r\nfor %%A in (%*) do echo [%%~A]\r\nexit /b 0\r\n").IsOk());
        REQUIRE(FFileSystem::WriteTextFile(GetProjectFile(), "[Project]\nName = \"Racer\"\n").IsOk());
    }

    /** Deletes the files */
    ~MSpacedFolders() { (void)FFileSystem::DeleteDirectoryRecursively(Root); }

    MSpacedFolders(const MSpacedFolders&) = delete;
    MSpacedFolders& operator=(const MSpacedFolders&) = delete;

    /** The engine's folder */
    [[nodiscard]] FString GetEngine() const { return FPath::Combine(Root, "Engine"); }

    /** The project's folder */
    [[nodiscard]] FString GetProject() const { return FPath::Combine(Root, "My Game"); }

    /** The project's file */
    [[nodiscard]] FString GetProjectFile() const { return FPath::Combine(GetProject(), "Racer.project"); }

    /** Waits until the build ends, and checks that Build.bat ran and got the project's folder in one piece */
    void CheckBuild(const TResult<TUniquePtr<MProjectBuildTask>>& Started) const
    {
        REQUIRE(Started.IsOk());
        MProjectBuildTask& Task = *Started.GetValue();
        const uint64 Start = FSystem::GetMonotonicNanoseconds();
        while (Task.IsBuilding() && FSystem::GetSecondsSince(Start) < 10.0)
        {
            FSystem::Sleep(0.02);
            Task.Update();
        }
        CHECK(Task.GetState() == EBuildState::Succeeded);
        CHECK(Task.GetLog().Contains(FString::Format("[{}]", GetProject())));
    }

private: // Variables
    /** The folder of both */
    FString Root;
};

TEST_CASE("A build runs when the folders of the engine and the project have spaces")
{
    const MSpacedFolders Folders;
    Folders.CheckBuild(
        MProjectBuildTask::Create(Folders.GetEngine(), Folders.GetProjectFile(), "Shipping", EBuildTarget::None));

    const TArray<FString> Arguments = {FString("--files"), FString("--project"), Folders.GetProject()};
    Folders.CheckBuild(MProjectBuildTask::CreateTool(Folders.GetEngine(), Arguments, "Writing the solution"));
}
#endif
