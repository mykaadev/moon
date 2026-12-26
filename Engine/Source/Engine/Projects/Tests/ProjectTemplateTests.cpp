#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Projects/Libraries/LProjectsLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("Projects - a new project gets the shared files and those of its template, which win")
{
    const FString Root = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonTemplateTest-{}", FGuid::NewGuid()));
    const FString Templates = LPathLibrary::Combine(Root, "Templates");
    const TArray<uint8> Mesh = {0x67, 0x00, 0x0D, 0x0A, 0xFF, 0x1A};
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Templates, "Shared/Content/Notes.md"), "Shared").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Templates, "Shared/Source/__ProjectName__/Game.cpp"), "class M{{ProjectName}};").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Templates, "Walk/Template.toml"), "[Template]\nName = \"Walk\"\n").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Templates, "Walk/Content/Notes.md"), "Walk").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Templates, "Walk/__ProjectName__.project"), "[Project]\nId = \"{{ProjectId}}\"\n").IsOk());
    REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::Combine(Templates, "Shared/Content/Shapes")).IsOk());
    REQUIRE(LFileSystemLibrary::WriteBinaryFile(LPathLibrary::Combine(Templates, "Shared/Content/Shapes/Box.glb"), Mesh).IsOk());

    REQUIRE(LFileSystemLibrary::WriteBinaryFile(LPathLibrary::Combine(Templates, "Walk/Picture.png"), Mesh).IsOk());

    // The folder of the shared files is no template, and the picture is for the Launcher only
    const TResult<TArray<FProjectTemplate>> Found = LProjectsLibrary::FindTemplates(Templates);
    REQUIRE(Found.IsOk());
    REQUIRE(Found->Num() == 1);
    CHECK((*Found)[0].Files.Num() == 4);
    CHECK(LPathLibrary::GetFileName((*Found)[0].PictureFile) == "Picture.png");

    const TResult<FString> Project = LProjectsLibrary::CreateFromTemplate((*Found)[0], "Hills", Root, "Engine");
    REQUIRE(Project.IsOk());
    const FString Directory = LPathLibrary::Combine(Root, "Hills");
    CHECK(LFileSystemLibrary::ReadTextFile(LPathLibrary::Combine(Directory, "Content/Notes.md")).GetValue() == "Walk");
    CHECK(LFileSystemLibrary::ReadTextFile(LPathLibrary::Combine(Directory, "Source/Hills/Game.cpp")).GetValue() == "class MHills;");
    CHECK(LFileSystemLibrary::ReadBinaryFile(LPathLibrary::Combine(Directory, "Content/Shapes/Box.glb")).GetValue() == Mesh);
    CHECK_FALSE(LFileSystemLibrary::Exists(LPathLibrary::Combine(Directory, "Template.toml")));
    CHECK_FALSE(LFileSystemLibrary::Exists(LPathLibrary::Combine(Directory, "Picture.png")));
    CHECK(LFileSystemLibrary::DeleteDirectoryRecursively(Root).IsOk());
}
