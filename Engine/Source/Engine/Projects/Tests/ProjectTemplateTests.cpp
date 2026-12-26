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

TEST_CASE("Projects - a new project gets the entity folders of its template, also deep in a disk")
{
    const FString Root = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonEntityTest-{}", FGuid::NewGuid()));
    const FString Templates = LPathLibrary::Combine(Root, "Templates");
    const FString Entity = FString::Format("Content/{}/__Entities__/{}.entity", FGuid::NewGuid(), FGuid::NewGuid());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Templates, "Walk/Template.toml"), "[Template]\nName = \"Walk\"\n").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Templates, "Walk/__ProjectName__.project"), "[Project]\n").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(LPathLibrary::Combine(Templates, "Walk"), Entity), "Name = \"{{ProjectName}}\"\n").IsOk());
    const TResult<TArray<FProjectTemplate>> Found = LProjectsLibrary::FindTemplates(Templates);
    REQUIRE(Found.IsOk());
    REQUIRE(Found->Num() == 1);

    // The entity's path gets 250 characters, just under the 260 that Windows allows
    FString Deep = LPathLibrary::Combine(Root, "Deep");
    while (LPathLibrary::Combine(LPathLibrary::Combine(Deep, "Hills"), Entity).Len() < 250)
    {
        Deep += "p";
    }
    for (const FString& Location : {Root, Deep})
    {
        const TResult<FString> Project = LProjectsLibrary::CreateFromTemplate((*Found)[0], "Hills", Location, "Engine");
        REQUIRE(Project.IsOk());
        const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(LPathLibrary::Combine(LPathLibrary::Combine(Location, "Hills"), Entity));
        REQUIRE(Text.IsOk());
        CHECK(Text.GetValue() == "Name = \"Hills\"\n");
    }
    CHECK(LFileSystemLibrary::DeleteDirectoryRecursively(Root).IsOk());
}

TEST_CASE("Projects - a new project does not get a name that its C++ code could not have")
{
    const FString Root = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonNameTest-{}", FGuid::NewGuid()));
    const FString Templates = LPathLibrary::Combine(Root, "Templates");
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Templates, "Walk/Template.toml"), "[Template]\nName = \"Walk\"\n").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Templates, "Walk/__ProjectName__.project"), "[Project]\nName = \"{{ProjectName}}\"\n").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Templates, "Code/Source/__ProjectName__/__ProjectName__.cs"), "class {{ProjectName}} : Game {}").IsOk());
    const TResult<TArray<FProjectTemplate>> Found = LProjectsLibrary::FindTemplates(Templates);
    REQUIRE(Found.IsOk());
    REQUIRE(Found->Num() == 1);
    for (const FStringView Name : {FStringView("Game"), FStringView("Module"), FStringView("MoonBuild"), FStringView("Dependencies"), FStringView("event"), FStringView("file")})
    {
        CAPTURE(Name);
        CHECK(LProjectsLibrary::CreateFromTemplate((*Found)[0], Name, Root, "Engine").IsError());
        CHECK_FALSE(LFileSystemLibrary::Exists(LPathLibrary::Combine(Root, Name)));

        // A project that has the name already opens as before, and stays without the code that could not be built
        const FString Project = LPathLibrary::Combine(Root, FString::Format("Older/{}", Name));
        const FString ProjectFile = LPathLibrary::Combine(Project, FString::Format("{}.project", Name));
        REQUIRE(LFileSystemLibrary::WriteTextFile(ProjectFile, FString::Format("[Project]\nName = \"{}\"\n", Name)).IsOk());
        CHECK(LProjectsLibrary::LoadDescriptor(ProjectFile).IsOk());
        CHECK(LProjectsLibrary::AddCode(Project, Name, Root).IsError());
        CHECK_FALSE(LProjectsLibrary::HasCode(Project));
    }
    CHECK(LProjectsLibrary::CreateFromTemplate((*Found)[0], "Event", Root, "Engine").IsOk());
    CHECK(LFileSystemLibrary::DeleteDirectoryRecursively(Root).IsOk());
}

TEST_CASE("Projects - a project has no code until it is given a module, and gets one only once")
{
    const FString Root = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonCodeTest-{}", FGuid::NewGuid()));
    const FString Engine = LPathLibrary::Combine(Root, "Engine");
    const FString Project = LPathLibrary::Combine(Root, "Hills");
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Engine, "Templates/Code/Source/__ProjectName__/__ProjectName__.cs"), "class {{ProjectName}} : Game {}").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Project, "Hills.project"), "[Project]\n").IsOk());
    CHECK(LPathLibrary::GetFileName(LProjectsLibrary::FindProjectFile(Project)) == "Hills.project");
    CHECK_FALSE(LProjectsLibrary::HasCode(Project));

    REQUIRE(LProjectsLibrary::AddCode(Project, "Hills", Engine).IsOk());
    CHECK(LProjectsLibrary::HasCode(Project));
    CHECK(LFileSystemLibrary::ReadTextFile(LPathLibrary::Combine(Project, "Source/Hills/Hills.cs")).GetValue() == "class Hills : Game {}");
    CHECK(LProjectsLibrary::AddCode(Project, "Hills", Engine).IsError());

    // With two project files, neither is chosen
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Project, "Valley.project"), "[Project]\n").IsOk());
    CHECK(LProjectsLibrary::FindProjectFile(Project).IsEmpty());
    CHECK(LFileSystemLibrary::DeleteDirectoryRecursively(Root).IsOk());
}
