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

TEST_CASE("Projects - a new project gets the entity folders of its template, also deep in a disk")
{
    const FString Root = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonEntityTest-{}", FGuid::NewGuid()));
    const FString Templates = FPath::Combine(Root, "Templates");
    const FString Entity = FString::Format("Content/{}/__Entities__/{}.entity", FGuid::NewGuid(), FGuid::NewGuid());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Templates, "Walk/Template.toml"), "[Template]\nName = \"Walk\"\n").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Templates, "Walk/__ProjectName__.project"), "[Project]\n").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(FPath::Combine(Templates, "Walk"), Entity), "Name = \"{{ProjectName}}\"\n").IsOk());
    const TResult<TArray<FProjectTemplate>> Found = FProjects::FindTemplates(Templates);
    REQUIRE(Found.IsOk());
    REQUIRE(Found->Num() == 1);

    // The entity's path gets 250 characters, just under the 260 that Windows allows
    FString Deep = FPath::Combine(Root, "Deep");
    while (FPath::Combine(FPath::Combine(Deep, "Hills"), Entity).Len() < 250)
    {
        Deep += "p";
    }
    for (const FString& Location : {Root, Deep})
    {
        const TResult<FString> Project = FProjects::CreateFromTemplate((*Found)[0], "Hills", Location, "Engine");
        REQUIRE(Project.IsOk());
        const TResult<FString> Text = FFileSystem::ReadTextFile(FPath::Combine(FPath::Combine(Location, "Hills"), Entity));
        REQUIRE(Text.IsOk());
        CHECK(Text.GetValue() == "Name = \"Hills\"\n");
    }
    CHECK(FFileSystem::DeleteDirectoryRecursively(Root).IsOk());
}

TEST_CASE("Projects - a new project does not get a name that its C++ code could not have")
{
    const FString Root = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonNameTest-{}", FGuid::NewGuid()));
    const FString Templates = FPath::Combine(Root, "Templates");
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Templates, "Walk/Template.toml"), "[Template]\nName = \"Walk\"\n").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Templates, "Walk/__ProjectName__.project"), "[Project]\nName = \"{{ProjectName}}\"\n").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Templates, "Code/Source/__ProjectName__/__ProjectName__.cs"), "class {{ProjectName}} : Game {}").IsOk());
    const TResult<TArray<FProjectTemplate>> Found = FProjects::FindTemplates(Templates);
    REQUIRE(Found.IsOk());
    REQUIRE(Found->Num() == 1);
    for (const FStringView Name : {FStringView("Game"), FStringView("Module"), FStringView("MoonBuild"), FStringView("Dependencies"), FStringView("event"), FStringView("file")})
    {
        CAPTURE(Name);
        CHECK(FProjects::CreateFromTemplate((*Found)[0], Name, Root, "Engine").IsError());
        CHECK_FALSE(FFileSystem::Exists(FPath::Combine(Root, Name)));

        // A project that has the name already opens as before, and stays without the code that could not be built
        const FString Project = FPath::Combine(Root, FString::Format("Older/{}", Name));
        const FString ProjectFile = FPath::Combine(Project, FString::Format("{}.project", Name));
        REQUIRE(FFileSystem::WriteTextFile(ProjectFile, FString::Format("[Project]\nName = \"{}\"\n", Name)).IsOk());
        CHECK(FProjects::LoadDescriptor(ProjectFile).IsOk());
        CHECK(FProjects::AddCode(Project, Name, Root).IsError());
        CHECK_FALSE(FProjects::HasCode(Project));
    }
    CHECK(FProjects::CreateFromTemplate((*Found)[0], "Event", Root, "Engine").IsOk());
    CHECK(FFileSystem::DeleteDirectoryRecursively(Root).IsOk());
}

TEST_CASE("Projects - a project has no code until it is given a module, and gets one only once")
{
    const FString Root = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonCodeTest-{}", FGuid::NewGuid()));
    const FString Engine = FPath::Combine(Root, "Engine");
    const FString Project = FPath::Combine(Root, "Hills");
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Engine, "Templates/Code/Source/__ProjectName__/__ProjectName__.cs"), "class {{ProjectName}} : Game {}").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Project, "Hills.project"), "[Project]\n").IsOk());
    CHECK(FPath::GetFileName(FProjects::FindProjectFile(Project)) == "Hills.project");
    CHECK_FALSE(FProjects::HasCode(Project));

    REQUIRE(FProjects::AddCode(Project, "Hills", Engine).IsOk());
    CHECK(FProjects::HasCode(Project));
    CHECK(FFileSystem::ReadTextFile(FPath::Combine(Project, "Source/Hills/Hills.cs")).GetValue() == "class Hills : Game {}");
    CHECK(FProjects::AddCode(Project, "Hills", Engine).IsError());

    // With two project files, neither is chosen
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Project, "Valley.project"), "[Project]\n").IsOk());
    CHECK(FProjects::FindProjectFile(Project).IsEmpty());
    CHECK(FFileSystem::DeleteDirectoryRecursively(Root).IsOk());
}
