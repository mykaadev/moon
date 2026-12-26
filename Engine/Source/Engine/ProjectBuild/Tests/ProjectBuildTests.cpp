#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Misc/Types/FGuid.h"
#include "ProjectBuild/Objects/MProjectBuildTask.h"

#include <doctest/doctest.h>

#if defined(_WIN32)
// An engine and a project in folders with spaces, whose Build.bat only prints what it gets
class MSpacedFolders final
{
public: // Functions
    /** Constructor. Writes the files */
    MSpacedFolders()
        : Root(LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("John Doe {}", FGuid::NewGuid())))
    {
        REQUIRE(LFileSystemLibrary::CreateDirectories(GetEngine()).IsOk());
        REQUIRE(LFileSystemLibrary::CreateDirectories(GetProject()).IsOk());
        REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(GetEngine(), "Build.bat"),
            "@echo off\r\nfor %%A in (%*) do echo [%%~A]\r\nexit /b 0\r\n").IsOk());
        REQUIRE(LFileSystemLibrary::WriteTextFile(GetProjectFile(), "[Project]\nName = \"Racer\"\n").IsOk());
    }

    /** Deletes the files */
    ~MSpacedFolders() { (void)LFileSystemLibrary::DeleteDirectoryRecursively(Root); }

    MSpacedFolders(const MSpacedFolders&) = delete;
    MSpacedFolders& operator=(const MSpacedFolders&) = delete;

    /** The engine's folder */
    [[nodiscard]] FString GetEngine() const { return LPathLibrary::Combine(Root, "Engine"); }

    /** The project's folder */
    [[nodiscard]] FString GetProject() const { return LPathLibrary::Combine(Root, "My Game"); }

    /** The project's file */
    [[nodiscard]] FString GetProjectFile() const { return LPathLibrary::Combine(GetProject(), "Racer.project"); }

    /** Waits until the build ends, and checks that Build.bat ran and got the project's folder in one piece */
    void CheckBuild(const TResult<TUniquePtr<MProjectBuildTask>>& Started) const
    {
        REQUIRE(Started.IsOk());
        MProjectBuildTask& Task = *Started.GetValue();
        const uint64 Start = LSystemLibrary::GetMonotonicNanoseconds();
        while (Task.IsBuilding() && LSystemLibrary::GetSecondsSince(Start) < 10.0)
        {
            LSystemLibrary::Sleep(0.02);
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
