#include "Projects/Library/FProjects.h"
#include "ProjectsTestHelpers.h"

TEST_CASE("Project names must be usable as folders, classes and targets")
{
    CHECK(FProjects::ValidateName("Sandbox").IsOk());
    CHECK(FProjects::ValidateName("My_Game2").IsOk());

    CHECK(FProjects::ValidateName("").IsError());
    CHECK(FProjects::ValidateName("2Fast").IsError());
    CHECK(FProjects::ValidateName("My Game").IsError());
    CHECK(FProjects::ValidateName("Game-1").IsError());
    CHECK(FProjects::ValidateName("ThisNameIsFarTooLongForAProjectName").IsError());
    CHECK(FProjects::ValidateName("Engine").IsError());
    CHECK(FProjects::ValidateName("core").IsError());
    CHECK(FProjects::ValidateName("Assets").IsError());
    CHECK(FProjects::ValidateName("ui").IsError());
    CHECK(FProjects::ValidateName("World").IsError());
    CHECK(FProjects::ValidateName("physics2d").IsError());
    CHECK(FProjects::ValidateName("EditorProgram").IsError());
    CHECK(FProjects::ValidateName("Rendering").IsError());
    CHECK(FProjects::ValidateName("terrain").IsError());
    CHECK(FProjects::ValidateName("GameUI").IsError());
    CHECK(FProjects::ValidateName("Box2D").IsError());
}

TEST_CASE("The engine's targets and libraries come from the build, so new ones are reserved too")
{
    CHECK(FProjects::ValidateName("Launcher").IsError());
    CHECK(FProjects::ValidateName("insights").IsError());
    CHECK(FProjects::ValidateName("ProjectBuild").IsError());
    CHECK(FProjects::ValidateName("EngineSettings").IsError());
    CHECK(FProjects::ValidateName("ThirdPartyImGui").IsError());
    CHECK(FProjects::ValidateName("cgltf").IsError());
    CHECK(FProjects::ValidateName("mikktspace").IsError());
    CHECK(FProjects::ValidateName("bc7enc").IsError());
    CHECK(FProjects::ValidateName("Vulkan").IsError());
    CHECK(FProjects::ValidateName("MoonMiner").IsOk());
}

TEST_CASE("A project descriptor survives a save and load")
{
    const MTemporaryDirectory Temporary;
    const FString File = FPath::Combine(Temporary.GetPath(), "Sandbox.project");

    FProjectDescriptor Original;
    Original.Name = "Sandbox";
    Original.Id = FGuid::NewGuid();
    Original.Version = "1.2.3";
    Original.Description = "A place to \"try\" things.";
    Original.GameSettings = FAssetId::New();
    REQUIRE(FProjects::SaveDescriptor(Original, File).IsOk());

    const TResult<FProjectDescriptor> Loaded = FProjects::LoadDescriptor(File);
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded->Name == "Sandbox");
    CHECK(Loaded->Id == Original.Id);
    CHECK(Loaded->Version == "1.2.3");
    CHECK(Loaded->Description == Original.Description);
    CHECK(Loaded->GameSettings == Original.GameSettings);
}

TEST_CASE("Loading reports problems with the file")
{
    const MTemporaryDirectory Temporary;

    const FString Broken = FPath::Combine(Temporary.GetPath(), "Broken.project");
    REQUIRE(FFileSystem::WriteTextFile(Broken, "[Project\nName = ").IsOk());
    CHECK(FProjects::LoadDescriptor(Broken).IsError());

    const FString Mismatch = FPath::Combine(Temporary.GetPath(), "Other.project");
    REQUIRE(FFileSystem::WriteTextFile(Mismatch, "[Project]\nName = \"Sandbox\"\n").IsOk());
    const TResult<FProjectDescriptor> MismatchResult = FProjects::LoadDescriptor(Mismatch);
    REQUIRE(MismatchResult.IsError());
    CHECK(MismatchResult.GetError().Message.Contains("Rename one"));

    const FString BadId = FPath::Combine(Temporary.GetPath(), "Game.project");
    REQUIRE(FFileSystem::WriteTextFile(BadId, "[Project]\nName = \"Game\"\nId = \"nope\"\n").IsOk());
    CHECK(FProjects::LoadDescriptor(BadId).IsError());

    CHECK(FProjects::LoadDescriptor(FPath::Combine(Temporary.GetPath(), "Missing.project")).IsError());
}

TEST_CASE("A project's source branch comes from the nearest .git/HEAD above it")
{
    const MTemporaryDirectory Temporary;
    const FString Game = FPath::Combine(Temporary.GetPath(), "Games/Arena");
    REQUIRE(FFileSystem::CreateDirectories(Game).IsOk());
    REQUIRE(FFileSystem::CreateDirectories(FPath::Combine(Temporary.GetPath(), ".git")).IsOk());
    const FString Head = FPath::Combine(Temporary.GetPath(), ".git/HEAD");
    REQUIRE(FFileSystem::WriteTextFile(Head, "ref: refs/heads/main\n").IsOk());
    CHECK(FProjects::FindSourceBranch(Game) == "main");
    REQUIRE(FFileSystem::WriteTextFile(Head, "0123456789abcdef\n").IsOk());
    CHECK(FProjects::FindSourceBranch(Game) == "01234567");
}
