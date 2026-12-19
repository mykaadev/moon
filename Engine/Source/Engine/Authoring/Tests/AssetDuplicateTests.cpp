#include "MAuthoringTestProject.h"

TEST_CASE("Duplicating a scene gives it a new id and copies its entity files")
{
    MAuthoringTestProject Project;
    (void)Project.Place("Rock");
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    const TResult<FCommandResult> Duplicated = Project.Run("asset.duplicate Scenes/Arena");
    REQUIRE(Duplicated.IsOk());
    const FString Copy = FPath::Combine(Project.Content, "Scenes/Arena_2.asset");
    REQUIRE(FFileSystem::IsFile(Copy));
    CHECK(FAssetFile::LoadMetaOf(Copy).Id == FAssetId(Duplicated->Asset));
    CHECK(FAssetFile::LoadMetaOf(Copy).Id != FAssetFile::LoadMetaOf(Project.Document->GetSceneFile()).Id);
    CHECK(*FAssetFile::LoadText(Copy) == *FAssetFile::LoadText(Project.Document->GetSceneFile()));
    const TResult<TArray<FString>> Copied = FScene::ReadObjectTexts(MAuthoringTestProject::GetEntities(Copy));
    REQUIRE(Copied.IsOk());
    CHECK(Copied->Num() > 0);
    CHECK(*Copied == *FScene::ReadObjectTexts(Project.Document->GetEntitiesDirectory()));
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

TEST_CASE("Deleting a folder takes the entity files of its prefabs with it, and undo brings them back")
{
    MAuthoringTestProject Project;
    REQUIRE(Project.Run("asset.duplicate Prefabs/Rock --folder=Copies").IsOk());
    const FString Entities = MAuthoringTestProject::GetEntities(FPath::Combine(Project.Content, "Copies/Rock.asset"));
    REQUIRE(FFileSystem::IsDirectory(Entities));
    REQUIRE(Project.Run("folder.delete Copies --force").IsOk());
    CHECK_FALSE(FFileSystem::Exists(FPath::GetDirectory(Entities)));
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(FScene::ReadObjectTexts(Entities)->Num() > 0);
}
