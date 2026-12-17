#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Projects/Library/FProjects.h"

#include <doctest/doctest.h>

TEST_CASE("Projects - a new project gets the shared files and those of its template, which win")
{
    const FString Root = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonTemplateTest-{}", FGuid::NewGuid()));
    const FString Templates = FPath::Combine(Root, "Templates");
    const TArray<uint8> Mesh = {0x67, 0x00, 0x0D, 0x0A, 0xFF, 0x1A};
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Templates, "Shared/Content/Notes.md"), "Shared").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Templates, "Shared/Source/__ProjectName__/Game.cpp"), "class M{{ProjectName}};").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Templates, "Walk/Template.toml"), "[Template]\nName = \"Walk\"\n").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Templates, "Walk/Content/Notes.md"), "Walk").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Templates, "Walk/__ProjectName__.project"), "[Project]\nId = \"{{ProjectId}}\"\n").IsOk());
    REQUIRE(FFileSystem::CreateDirectories(FPath::Combine(Templates, "Shared/Content/Shapes")).IsOk());
    REQUIRE(FFileSystem::WriteBinaryFile(FPath::Combine(Templates, "Shared/Content/Shapes/Box.glb"), Mesh).IsOk());

    REQUIRE(FFileSystem::WriteBinaryFile(FPath::Combine(Templates, "Walk/Picture.png"), Mesh).IsOk());

    // The folder of the shared files is no template, and the picture is for the Launcher only
    const TResult<TArray<FProjectTemplate>> Found = FProjects::FindTemplates(Templates);
    REQUIRE(Found.IsOk());
    REQUIRE(Found->Num() == 1);
    CHECK((*Found)[0].Files.Num() == 4);
    CHECK(FPath::GetFileName((*Found)[0].PictureFile) == "Picture.png");

    const TResult<FString> Project = FProjects::CreateFromTemplate((*Found)[0], "Hills", Root, "Engine");
    REQUIRE(Project.IsOk());
    const FString Directory = FPath::Combine(Root, "Hills");
    CHECK(FFileSystem::ReadTextFile(FPath::Combine(Directory, "Content/Notes.md")).GetValue() == "Walk");
    CHECK(FFileSystem::ReadTextFile(FPath::Combine(Directory, "Source/Hills/Game.cpp")).GetValue() == "class MHills;");
    CHECK(FFileSystem::ReadBinaryFile(FPath::Combine(Directory, "Content/Shapes/Box.glb")).GetValue() == Mesh);
    CHECK_FALSE(FFileSystem::Exists(FPath::Combine(Directory, "Template.toml")));
    CHECK_FALSE(FFileSystem::Exists(FPath::Combine(Directory, "Picture.png")));
    CHECK(FFileSystem::DeleteDirectoryRecursively(Root).IsOk());
}