#include "MAuthoringTestProject.h"

TEST_CASE("Duplicating a scene that holds another asset in its folder is refused before anything is written")
{
    MAuthoringTestProject Project;
    (void)Project.Place("Rock");
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    const FString Folder = FPath::GetDirectory(Project.Document->GetSceneFile());
    const FString Mesh = FPath::Combine(Folder, "Meshes/Crate.glb");
    REQUIRE(FFileSystem::WriteTextFile(Mesh, "mesh").IsOk());
    (void)MAuthoringTestProject::WriteMeta(Mesh, "Mesh");
    REQUIRE(Project.Registry->Rescan().IsOk());

    const TResult<FCommandResult> Duplicated = Project.Run("asset.duplicate Scenes/Arena");
    REQUIRE(Duplicated.IsError());
    CHECK(Duplicated.GetError().Message.Contains("Meshes/Crate.glb"));
    CHECK_FALSE(FFileSystem::Exists(FPath::Combine(Project.Content, "Scenes/Arena_2")));
    CHECK(Project.Registry->Rescan().IsOk());
}

TEST_CASE("A duplicated scene is an asset of its own that the project loads")
{
    MAuthoringTestProject Project;
    const FEntityId Root = Project.Place("Rock").GetId();
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    REQUIRE(Project.Run("asset.duplicate Scenes/Arena").IsOk());
    CHECK(Project.Rescanned.IsOk());
    const FAssetId Original = Project.Document->GetAssetId();
    REQUIRE(Project.Run("scene.open Arena_2").IsOk());
    CHECK(Project.Document->GetAssetId() != Original);
    CHECK(Project.World->FindById(Root).IsValid());
}
