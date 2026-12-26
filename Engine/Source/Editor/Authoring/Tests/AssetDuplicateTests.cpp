#include "MAuthoringTestProject.h"

TEST_CASE("Duplicating a scene gives it a new id and copies its entity files")
{
    MAuthoringTestProject Project;
    (void)Project.Place("Rock");
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    const TResult<FCommandResult> Duplicated = Project.Run("asset.duplicate Scenes/Arena");
    REQUIRE(Duplicated.IsOk());
    const FString Copy = LPathLibrary::Combine(Project.Content, "Scenes/Arena_2.asset");
    REQUIRE(LFileSystemLibrary::IsFile(Copy));
    CHECK(LAssetFileLibrary::LoadMetaOf(Copy).Id == FAssetId(Duplicated->Asset));
    CHECK(LAssetFileLibrary::LoadMetaOf(Copy).Id != LAssetFileLibrary::LoadMetaOf(Project.Document->GetSceneFile()).Id);
    CHECK(*LAssetFileLibrary::LoadText(Copy) == *LAssetFileLibrary::LoadText(Project.Document->GetSceneFile()));
    const TResult<TArray<FString>> Copied = LSceneLibrary::ReadObjectTexts(MAuthoringTestProject::GetEntities(Copy));
    REQUIRE(Copied.IsOk());
    CHECK(Copied->Num() > 0);
    CHECK(*Copied == *LSceneLibrary::ReadObjectTexts(Project.Document->GetEntitiesDirectory()));
}

TEST_CASE("Deleting a folder takes the entity files of its prefabs with it, and undo brings them back")
{
    MAuthoringTestProject Project;
    REQUIRE(Project.Run("asset.duplicate Prefabs/Rock --folder=Copies").IsOk());
    const FString Entities = MAuthoringTestProject::GetEntities(LPathLibrary::Combine(Project.Content, "Copies/Rock.asset"));
    REQUIRE(LFileSystemLibrary::IsDirectory(Entities));
    REQUIRE(Project.Run("folder.delete Copies --force").IsOk());
    CHECK_FALSE(LFileSystemLibrary::Exists(LPathLibrary::GetDirectory(Entities)));
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(LSceneLibrary::ReadObjectTexts(Entities)->Num() > 0);
}
