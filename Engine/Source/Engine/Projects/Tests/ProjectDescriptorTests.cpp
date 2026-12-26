#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Projects/Libraries/LProjectsLibrary.h"
#include "Projects/Types/FProjectDescriptor.h"

#include <doctest/doctest.h>

TEST_CASE("Projects - a project file keeps everything it names when it is saved and loaded")
{
    FProjectDescriptor Project;
    Project.Name = "Walk";
    Project.Id = FGuid::NewGuid();
    Project.Title = "A Walk";
    Project.Icon = FAssetId(FGuid::NewGuid());
    Project.Version = "1.2.0";
    Project.Description = "A walk \"outside\".";
    Project.GameSettings = FAssetId(FGuid::NewGuid());
    Project.StartupScene = FAssetId(FGuid::NewGuid());
    Project.InputActions = FAssetId(FGuid::NewGuid());
    Project.Scenes.Add(FAssetId(FGuid::NewGuid()));
    const FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonProjectTest-{}", FGuid::NewGuid()));
    const FString File = LPathLibrary::Combine(Directory, "Walk.project");
    REQUIRE(LProjectsLibrary::SaveDescriptor(Project, File).IsOk());

    const TResult<FProjectDescriptor> Loaded = LProjectsLibrary::LoadDescriptor(File);
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded->Name == Project.Name);
    CHECK(Loaded->Id == Project.Id);
    CHECK(Loaded->GetTitle() == "A Walk");
    CHECK(Loaded->Icon == Project.Icon);
    CHECK(Loaded->Scenes == Project.Scenes);
    CHECK(Loaded->HasScene(Project.StartupScene));
    CHECK_FALSE(Loaded->HasScene(FAssetId(FGuid::NewGuid())));
    CHECK(Loaded->Version == Project.Version);
    CHECK(Loaded->Description == Project.Description);
    CHECK(Loaded->GameSettings == Project.GameSettings);
    CHECK(Loaded->StartupScene == Project.StartupScene);
    CHECK(Loaded->InputActions == Project.InputActions);
    CHECK(LFileSystemLibrary::DeleteDirectoryRecursively(Directory).IsOk());
}