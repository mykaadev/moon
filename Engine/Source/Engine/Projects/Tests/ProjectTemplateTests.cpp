#include "Projects/Data/FProjectTemplate.h"
#include "Projects/Library/FProjects.h"
#include "ProjectsTestHelpers.h"

/** Writes a small template into Root/Templates/Tiny and returns the Templates folder */
static FString WriteTinyTemplate(const FString& Root)
{
    const FString Templates = FPath::Combine(Root, "Templates");
    const FString Tiny = FPath::Combine(Templates, "Tiny");
    REQUIRE(FFileSystem::CreateDirectories(FPath::Combine(Tiny, "Source/__ProjectName__")).IsOk());

    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Tiny, "Template.toml"),
        "[Template]\nName = \"Tiny\"\nDescription = \"For tests.\"\n")
            .IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Tiny, "__ProjectName__.project"),
        "[Project]\nName = \"{{ProjectName}}\"\nId = \"{{ProjectId}}\"\n")
            .IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Tiny, "Source/__ProjectName__/Notes.txt"),
        "Engine: {{EngineDirectory}}\n")
            .IsOk());
    return Templates;
}

TEST_CASE("Templates are found by their Template.toml")
{
    const MTemporaryDirectory Temporary;
    const FString Templates = WriteTinyTemplate(Temporary.GetPath());
    REQUIRE(FFileSystem::CreateDirectories(FPath::Combine(Templates, "NotATemplate")).IsOk());

    const TResult<TArray<FProjectTemplate>> Found = FProjects::FindTemplates(Templates);
    REQUIRE(Found.IsOk());
    REQUIRE(Found->Num() == 1);
    CHECK(Found.GetValue()[0].Name == "Tiny");
    CHECK(Found.GetValue()[0].Description == "For tests.");
    // The template's own file is not copied, so it is not listed
    const TArray<FString>& Files = Found.GetValue()[0].Files;
    REQUIRE(Files.Num() == 2);
    CHECK(Files[0] == "Source/__ProjectName__/Notes.txt");
    CHECK(Files[1] == "__ProjectName__.project");
}

TEST_CASE("Creating a project copies the template and fills in placeholders")
{
    const MTemporaryDirectory Temporary;
    const FString Templates = WriteTinyTemplate(Temporary.GetPath());
    const FProjectTemplate Template = FProjects::FindTemplates(Templates).GetValue()[0];
    const FString Parent = FPath::Combine(Temporary.GetPath(), "Projects");

    const TResult<FString> ProjectFile = FProjects::CreateFromTemplate(Template, "MyGame", Parent, "/opt/Engine");
    REQUIRE(ProjectFile.IsOk());
    CHECK(ProjectFile.GetValue() == FPath::Combine(Parent, "MyGame/MyGame.project"));

    const TResult<FProjectDescriptor> Descriptor = FProjects::LoadDescriptor(ProjectFile.GetValue());
    REQUIRE(Descriptor.IsOk());
    CHECK(Descriptor->Name == "MyGame");
    CHECK(Descriptor->Id.IsValid());

    const TResult<FString> Notes = FFileSystem::ReadTextFile(FPath::Combine(Parent, "MyGame/Source/MyGame/Notes.txt"));
    REQUIRE(Notes.IsOk());
    CHECK(Notes.GetValue() == "Engine: /opt/Engine\n");

    CHECK_FALSE(FFileSystem::Exists(FPath::Combine(Parent, "MyGame/Template.toml")));
}

TEST_CASE("The engine's Blank template creates a loadable project")
{
    const FString EngineTemplates = FPath::Combine(ENGINE_DIRECTORY, "Templates");
    const TResult<TArray<FProjectTemplate>> Found = FProjects::FindTemplates(EngineTemplates);
    REQUIRE(Found.IsOk());
    const FProjectTemplate* Blank = Found->FindByPredicate([](const FProjectTemplate& Template)
    {
        return Template.Name == "Blank";
    });
    REQUIRE(Blank != nullptr);

    const MTemporaryDirectory Temporary;
    const TResult<FString> ProjectFile = FProjects::CreateFromTemplate(*Blank, "BlankCheck", Temporary.GetPath(), "/opt/Engine");
    REQUIRE(ProjectFile.IsOk());
    CHECK(FProjects::LoadDescriptor(ProjectFile.GetValue()).IsOk());

    const FString ProjectDirectory = FPath::GetDirectory(ProjectFile.GetValue());
    CHECK(FFileSystem::IsFile(FPath::Combine(ProjectDirectory, "Source/BlankCheck/Private/Game/MBlankCheckGame.cpp")));
    CHECK(FFileSystem::IsFile(FPath::Combine(ProjectDirectory, "Source/BlankCheck/Private/MBlankCheckModule.cpp")));

    // No placeholder may survive in any created file
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(ProjectDirectory, true);
    REQUIRE(Files.IsOk());
    for (const FString& File : Files.GetValue())
    {
        CHECK_FALSE(File.Contains("__ProjectName__"));
        CHECK_FALSE(FFileSystem::ReadTextFile(File)->Contains("{{"));
    }
}

TEST_CASE("Creating a project refuses bad names and existing folders")
{
    const MTemporaryDirectory Temporary;
    const FString Templates = WriteTinyTemplate(Temporary.GetPath());
    const FProjectTemplate Template = FProjects::FindTemplates(Templates).GetValue()[0];
    const FString Parent = FPath::Combine(Temporary.GetPath(), "Projects");

    CHECK(FProjects::CreateFromTemplate(Template, "Bad Name", Parent, "/opt/Engine").IsError());
    CHECK(FProjects::CreateFromTemplate(Template, "Game", "", "/opt/Engine").IsError());

    REQUIRE(FProjects::CreateFromTemplate(Template, "Game", Parent, "/opt/Engine").IsOk());
    const TResult<FString> Again = FProjects::CreateFromTemplate(Template, "Game", Parent, "/opt/Engine");
    REQUIRE(Again.IsError());
    CHECK(Again.GetError().Message.Contains("not empty"));
}

TEST_CASE("A template without a project file fails and leaves nothing behind")
{
    const MTemporaryDirectory Temporary;
    const FString Templates = WriteTinyTemplate(Temporary.GetPath());
    REQUIRE(FFileSystem::DeleteFile(FPath::Combine(Templates, "Tiny/__ProjectName__.project")).IsOk());
    const FProjectTemplate Template = FProjects::FindTemplates(Templates).GetValue()[0];
    const FString Parent = FPath::Combine(Temporary.GetPath(), "Projects");

    // A new folder goes away again
    REQUIRE(FProjects::CreateFromTemplate(Template, "Game", Parent, "/opt/Engine").IsError());
    CHECK_FALSE(FFileSystem::Exists(FPath::Combine(Parent, "Game")));

    // A folder that was there, empty, stays, and stays empty
    const FString Empty = FPath::Combine(Parent, "Other");
    REQUIRE(FFileSystem::CreateDirectories(Empty).IsOk());
    REQUIRE(FProjects::CreateFromTemplate(Template, "Other", Parent, "/opt/Engine").IsError());
    CHECK(FFileSystem::IsDirectory(Empty));
    CHECK(FFileSystem::IsDirectoryEmpty(Empty));
}
