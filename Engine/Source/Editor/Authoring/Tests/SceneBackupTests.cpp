#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "MAuthoringTestProject.h"

// The backup of the open document, through the text that a file holds
static FSceneBackup KeepAsText(MSceneDocument& Document)
{
    const FStructInfo& Info = LReflectionLibrary::GetStruct<FSceneBackup>();
    const FSceneBackup Written = Document.WriteBackup();
    const FString Text = LPropertyTextLibrary::WriteDocument(Info, &Written, "Backup");
    FSceneBackup Read;
    REQUIRE(LPropertyTextLibrary::ReadDocument(Info, &Read, Text, "Backup").IsOk());
    return Read;
}

TEST_CASE("A backup brings changed, new and deleted objects back, and one undo takes them away")
{
    MAuthoringTestProject Project;
    (void)MAuthoringTestProject::AddSprite(*Project.World, "Wall", MAuthoringTestProject::Gray);
    const FEntity Lamp = MAuthoringTestProject::AddSprite(*Project.World, "Lamp", MAuthoringTestProject::Gray);
    const FEntity Bulb = MAuthoringTestProject::AddSprite(*Project.World, "Bulb", MAuthoringTestProject::Gray);
    REQUIRE(Bulb.SetParent(Lamp));
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    REQUIRE(Project.Run("property.set --entity=Lamp --path=Sprite.Size --value=[4, 4]").IsOk());
    REQUIRE(Project.Run("entity.delete Wall").IsOk());
    REQUIRE(Project.Run("entity.duplicate Bulb").IsOk());
    const int32 Unsaved = Project.Document->GetUnsavedCount();
    const TArray<FString> Names = Project.Document->GetUnsavedNames();
    const FSceneBackup Backup = KeepAsText(*Project.Document);
    CHECK(Backup.Objects.Num() == 3);
    CHECK(Backup.Asset == Project.Document->GetAssetId());

    // The files are as they were; the backup changes only the world
    Project.Reopen();
    CHECK(Project.Document->GetUnsavedCount() == 0);
    REQUIRE(Project.Document->RestoreBackup(Backup).IsOk());
    CHECK(Project.Document->GetUnsavedCount() == Unsaved);
    CHECK(Project.Document->GetUnsavedNames() == Names);
    CHECK(Project.World->FindEntity("Lamp").GetComponent<CSpriteComponent>().Size == FVector2(4.0f, 4.0f));
    CHECK(Project.World->FindEntity("Bulb").GetParent() == Project.World->FindEntity("Lamp"));
    CHECK(!Project.World->FindEntity("Wall").IsValid());

    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(Project.Document->GetUnsavedCount() == 0);
    CHECK(Project.World->FindEntity("Wall").IsValid());
    REQUIRE(Project.Transactions.Redo().IsOk());
    CHECK(Project.Document->GetUnsavedNames() == Names);
}

TEST_CASE("A backup brings back what an instance changes, with what the scene put under it")
{
    MAuthoringTestProject Project;
    const FEntity Root = Project.Place("Rock");
    const FEntityId RootId = Root.GetId();
    const FEntity Moss = MAuthoringTestProject::AddSprite(*Project.World, "Moss", MAuthoringTestProject::Red);
    REQUIRE(Moss.SetParent(SPrefabLibrarySubsystem::GetInstanceEntities(Root)[1]));
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    REQUIRE(Project.Run("property.set --entity=Crystal --path=Sprite.Size --value=[9, 9]").IsOk());
    const FSceneBackup Backup = KeepAsText(*Project.Document);
    Project.Reopen();
    REQUIRE(Project.Document->RestoreBackup(Backup).IsOk());
    CHECK(Project.World->FindEntity("Crystal").GetComponent<CSpriteComponent>().Size == FVector2(9.0f, 9.0f));
    CHECK(Project.World->FindEntity("Moss").GetParent() == Project.World->FindEntity("Crystal"));
    CHECK(SPrefabLibrarySubsystem::GetInstanceEntities(Project.World->FindById(RootId)).Num() == 2);
    CHECK(Project.Document->GetUnsavedCount() == 1);
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(Project.Document->GetUnsavedCount() == 0);
    CHECK(Project.World->FindEntity("Moss").GetParent() == Project.World->FindEntity("Crystal"));
}

TEST_CASE("A backup of a scene without a file keeps one settings entity, and a broken one changes nothing")
{
    MAuthoringTestProject Project;
    (void)MAuthoringTestProject::AddSprite(*Project.World, "Wall", MAuthoringTestProject::Gray);
    Project.Document->GetSettings().SetName("My Settings");
    Project.Transactions.Begin("Change", EChangeSource::Tool);
    Project.Transactions.Created(Project.World->FindEntity("Wall"));
    Project.Transactions.End();
    FSceneBackup Backup = KeepAsText(*Project.Document);
    Project.Document->New();
    REQUIRE(Project.Document->RestoreBackup(Backup).IsOk());
    CHECK(Project.World->FindEntity("Wall").IsValid());
    int32 Settings = 0;
    Project.World->Each<CSceneSettingsComponent>([&Settings](FEntity, const CSceneSettingsComponent&)
    {
        ++Settings;
    });
    CHECK(Settings == 1);
    CHECK(Project.Document->GetSettings().GetName() == "My Settings");

    Backup.Objects[0].Text = "[Object";
    const uint64 Changes = Project.Transactions.GetChangeCount();
    CHECK(Project.Document->RestoreBackup(Backup).IsError());
    CHECK(Project.Transactions.GetChangeCount() == Changes);
}
