
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MAuthoringTestProject.h"

// Saves an instance of Rock with changed values and a plain entity in scene Arena, left open
struct FChangedRock final
{
    /** Constructor */
    explicit FChangedRock(MAuthoringTestProject& Project)
    {
        const FEntity Root = Project.Place("Rock");
        RootId = Root.GetId();
        const FEntity Crystal = SPrefabLibrarySubsystem::GetInstanceEntities(Root)[1];
        CrystalPath = Crystal.GetComponent<CPrefabLinkComponent>().Path;

        // White is the type's own default, so only the file says it was changed
        Root.EditComponent<CTransformComponent>().Local.Location = FVector(10.0f, 0.0f, 0.0f);
        Root.EditComponent<CSpriteComponent>().Tint = FColor::White();
        Root.EditComponent<CSpriteComponent>().Size = FVector2(32.0f, 8.0f);
        Crystal.SetName("Big Crystal");
        Crystal.EditComponent<CSpriteComponent>().Tint = MAuthoringTestProject::Red;
        const FEntity Moss = MAuthoringTestProject::AddSprite(*Project.World, "Moss", MAuthoringTestProject::Red);
        REQUIRE(Moss.SetParent(Crystal));
        MossId = Moss.GetId();
        REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    }

    /** Checks that the instance is whole, with everything it changed and its moss in place */
    void CheckComplete(const MAuthoringTestProject& Project) const
    {
        const FEntity Root = Project.World->FindById(RootId);
        const FEntity Crystal = Project.FindMember(RootId, CrystalPath);
        const FEntity Moss = Project.World->FindById(MossId);
        REQUIRE(Root.IsValid());
        REQUIRE(Crystal.IsValid());
        REQUIRE(Moss.IsValid());
        CHECK(Root.GetComponent<CSpriteComponent>().Tint == FColor::White());
        CHECK(Root.GetComponent<CSpriteComponent>().Size == FVector2(32.0f, 8.0f));
        CHECK(Crystal.GetName() == "Big Crystal");
        CHECK(Crystal.GetParent() == Root);
        CHECK(Crystal.GetComponent<CSpriteComponent>().Tint == MAuthoringTestProject::Red);
        CHECK(Moss.GetParent() == Crystal);
    }

    /** The id of the instance's root */
    FEntityId RootId;

    /** The path of the crystal in the prefab */
    FString CrystalPath;

    /** The id of the entity that the scene put under the crystal */
    FEntityId MossId;
};

TEST_CASE("A scene saved while a prefab is missing keeps what its instance changes, and the instance is whole when the prefab is back")
{
    MAuthoringTestProject Project;
    const FChangedRock Rock(Project);
    Project.HidePrefab("Rock", true);
    Project.Reopen();

    // Every object is edited, so each of their files is written
    const FEntity Root = Project.World->FindById(Rock.RootId);
    REQUIRE(Root.IsValid());
    CHECK_FALSE(Project.FindMember(Rock.RootId, Rock.CrystalPath).IsValid());
    REQUIRE(Project.Run("entity.rename --entity=Rock --name=Boulder").IsOk());
    REQUIRE(Project.Run("property.set --entity=Boulder --path=Transform.Local.Location --value=[50, 0, 0]").IsOk());
    REQUIRE(Project.Run("property.set --entity=Moss --path=Sprite.Size --value=[4, 4]").IsOk());
    CHECK(Project.Document->GetUnsavedCount() == 2);
    REQUIRE(Project.Run("file.saveAll").IsOk());

    // Opened and saved again without the prefab, as a second person would
    Project.Reopen();
    REQUIRE(Project.Run("property.set --entity=Moss --path=Sprite.Size --value=[5, 5]").IsOk());
    REQUIRE(Project.Run("property.set --entity=Boulder --path=Transform.Local.Location --value=[60, 0, 0]").IsOk());
    REQUIRE(Project.Run("file.saveAll").IsOk());

    CHECK_FALSE(Project.Document->HasReturnedPrefab());
    Project.HidePrefab("Rock", false);
    CHECK(Project.Document->HasReturnedPrefab());
    Project.Reopen();
    CHECK_FALSE(Project.Document->HasReturnedPrefab());
    Rock.CheckComplete(Project);
    const FEntity Whole = Project.World->FindById(Rock.RootId);
    CHECK(Whole.GetName() == "Boulder");
    CHECK(Whole.GetComponent<CTransformComponent>().Local.Location.X == 60.0f);
    CHECK(Project.World->FindById(Rock.MossId).GetComponent<CSpriteComponent>().Size == FVector2(5.0f, 5.0f));
}

TEST_CASE("An instance whose prefab is missing keeps its changes through a delete and its undo, and takes new ones")
{
    MAuthoringTestProject Project;
    const FChangedRock Rock(Project);
    Project.HidePrefab("Rock", true);
    Project.Reopen();
    CHECK(Project.Run("prefab.unpack --entity=Rock").IsError());
    REQUIRE(Project.Run("property.set --entity=Rock --path=Sprite.Size --value=[2, 2]").IsOk());
    REQUIRE(Project.Run("entity.delete --entities=Rock").IsOk());
    (void)Project.Transactions.Undo();
    (void)Project.Transactions.Undo();
    REQUIRE(Project.Run("entity.rename --entity=Rock --name=Boulder").IsOk());
    REQUIRE(Project.Run("file.saveAll").IsOk());
    Project.HidePrefab("Rock", false);
    Project.Reopen();
    Rock.CheckComplete(Project);
}

TEST_CASE("A prefab that goes missing while its instance is open keeps the instance's changes, and only those")
{
    MAuthoringTestProject Project;
    const FChangedRock Rock(Project);
    const FString Before = Project.ReadObject(Rock.RootId);
    Project.HidePrefab("Rock", true);
    CHECK(Project.Document->GetUnsavedNames().IsEmpty());
    REQUIRE(Project.Run("property.set --entity=Rock --path=Transform.Local.Location --value=[50, 0, 0]").IsOk());
    REQUIRE(Project.Run("file.saveAll").IsOk());
    const FString Saved = Project.ReadObject(Rock.RootId);
    CHECK(Saved == Before.Replace("[10.0, 0.0, 0.0]", "[50.0, 0.0, 0.0]"));
    Project.HidePrefab("Rock", false);
    Project.Reopen();
    Rock.CheckComplete(Project);
}

TEST_CASE("A broken prefab inside another one does not lose what a scene's instance changes on its entities")
{
    MAuthoringTestProject Project;

    // The prefab Hill holds a rock, and the scene's hill names the rock's crystal anew
    const TUniquePtr<MWorld> Source = MWorld::Create();
    const FEntity Top = MAuthoringTestProject::AddSprite(*Source, "Hill", MAuthoringTestProject::Gray);
    REQUIRE(Project.Library->Instantiate(*Source, Project.RockId, Top).IsOk());
    (void)Project.WritePrefab("Hill", *Source);
    REQUIRE(Project.Registry->Rescan().IsOk());
    const FEntity Hill = Project.Place("Hill");
    const FEntityId HillId = Hill.GetId();
    const FEntity Crystal = SPrefabLibrarySubsystem::GetInstanceEntities(Hill)[2];
    const FString Path = Crystal.GetComponent<CPrefabLinkComponent>().Path;
    Crystal.SetName("Big Crystal");
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());

    // One entity file of Rock is not TOML for a while
    const FString Entities = MAuthoringTestProject::GetEntities(Project.GetPrefabFile("Rock"));
    const FString RockFile = (*LFileSystemLibrary::ListFiles(Entities))[0];
    const FString Good = *LFileSystemLibrary::ReadTextFile(RockFile);
    REQUIRE(LFileSystemLibrary::WriteTextFile(RockFile, "<<<<<<< HEAD").IsOk());
    Project.ReadContentAgain();

    // Saved from the scene that was open already, then from the scene opened without the rock
    REQUIRE(Project.Run("entity.rename --entity=Hill --name=Mound").IsOk());
    REQUIRE(Project.Run("file.saveAll").IsOk());
    CHECK(Project.ReadObject(HillId).Contains("Big Crystal"));
    Project.Reopen();
    REQUIRE(Project.Run("entity.rename --entity=Mound --name=Hill").IsOk());
    REQUIRE(Project.Run("file.saveAll").IsOk());

    REQUIRE(LFileSystemLibrary::WriteTextFile(RockFile, Good).IsOk());
    Project.ReadContentAgain();
    Project.Reopen();
    REQUIRE(Project.FindMember(HillId, Path).IsValid());
    CHECK(Project.FindMember(HillId, Path).GetName() == "Big Crystal");
}
