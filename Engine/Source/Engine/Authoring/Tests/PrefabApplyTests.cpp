#include "MAuthoringTestProject.h"

// Each entity's object text in a project's scene, and each file of its prefab Rock, to compare before and after
struct FApplyState final
{
    /** Constructor */
    explicit FApplyState(const MAuthoringTestProject& Project)
    {
        for (const MEntity Entity : Project.World->GetAuthoredEntities())
        {
            Entities.Add(Entity.GetId(), FScene::WriteEntity(Entity, Project.Types));
        }
        const FString Objects = FScene::GetObjectsDirectory(Project.GetPrefabFile("Rock"));
        for (const FString& File : *FFileSystem::ListFiles(Objects))
        {
            Files.Add(File, *FFileSystem::ReadTextFile(File));
        }
    }

    [[nodiscard]] bool operator==(const FApplyState& Other) const = default;

    /** The values of each entity, by its id */
    TMap<FEntityId, FString> Entities;

    /** The text of each object file of the prefab, by its path */
    TMap<FString, FString> Files;
};

TEST_CASE("One undo takes an applied change back from the prefab and every copy, and redo applies it again")
{
    MAuthoringTestProject Project;
    const MEntity Changed = Project.Place("Rock");
    const MEntity Follower = Project.Place("Rock");
    const MEntity Own = Project.Place("Rock");
    Own.EditComponent<FSpriteComponent>().Tint = MAuthoringTestProject::Red;
    Own.EditComponent<FSpriteComponent>().Size = FVector2(7.0f, 7.0f);
    Changed.EditComponent<FSpriteComponent>().Tint = MAuthoringTestProject::Red;
    const MEntity ChangedCrystal = MPrefabLibrary::GetInstanceEntities(Changed)[1];
    ChangedCrystal.EditComponent<FSpriteComponent>().Size = FVector2(3.0f, 3.0f);
    ChangedCrystal.SetName("Big Crystal");
    const FApplyState Before(Project);
    const int32 Done = Project.Transactions.GetDoneCount();

    REQUIRE(Project.Run(FString::Format("prefab.apply --entity=#{}", Changed.GetNumber())).IsOk());
    const FApplyState After(Project);
    const MEntity FollowerCrystal = MPrefabLibrary::GetInstanceEntities(Follower)[1];
    CHECK(Follower.GetComponent<FSpriteComponent>().Tint == MAuthoringTestProject::Red);
    CHECK(FollowerCrystal.GetComponent<FSpriteComponent>().Size == FVector2(3.0f, 3.0f));
    CHECK(FollowerCrystal.GetName() == "Big Crystal");
    CHECK(Own.GetComponent<FSpriteComponent>().Size == FVector2(7.0f, 7.0f));
    CHECK(After.Files != Before.Files);
    CHECK(Project.Transactions.GetDoneCount() == Done + 1);

    (void)Project.Transactions.Undo();
    CHECK(FApplyState(Project) == Before);
    CHECK(Project.Library->FindPath(Project.RockId, "").GetComponent<FSpriteComponent>().Tint == MAuthoringTestProject::Gray);
    (void)Project.Transactions.Redo();
    CHECK(FApplyState(Project) == After);
    CHECK(Project.Library->FindPath(Project.RockId, "").GetComponent<FSpriteComponent>().Tint == MAuthoringTestProject::Red);
    (void)Project.Transactions.Undo();
    CHECK(FApplyState(Project) == Before);
}

TEST_CASE("Undoing an apply is refused when the prefab's files changed since, and changes nothing")
{
    MAuthoringTestProject Project;
    const MEntity Changed = Project.Place("Rock");
    (void)Project.Place("Rock");
    Changed.EditComponent<FSpriteComponent>().Tint = MAuthoringTestProject::Red;
    REQUIRE(Project.Run(FString::Format("prefab.apply --entity=#{} --path=Sprite.Tint", Changed.GetNumber())).IsOk());

    // Another program edits the prefab after the apply
    const FString RootFile = FScene::GetObjectFile(
        Project.GetPrefabFile("Rock"), Project.Library->FindPath(Project.RockId, "").GetId());
    const FString Edited = FFileSystem::ReadTextFile(RootFile)->Replace("Tint = \"#FF0000FF\"", "Tint = \"#00FF00FF\"");
    REQUIRE(FFileSystem::WriteTextFile(RootFile, Edited).IsOk());
    const FApplyState State(Project);
    const int32 Done = Project.Transactions.GetDoneCount();
    (void)Project.Transactions.Undo();
    CHECK(FApplyState(Project) == State);
    CHECK(Project.Transactions.GetDoneCount() == Done);
}

TEST_CASE("The instances in another open document follow an applied change, its undo and a saved prefab")
{
    MAuthoringTestProject Project;
    const MEntity Changed = Project.Place("Rock");
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());

    // The prefab Hill, which holds a rock, is open beside the scene
    const TUniquePtr<MWorld> Source = MWorld::Create();
    const MEntity Top = MAuthoringTestProject::AddSprite(*Source, "Hill", MAuthoringTestProject::Gray);
    REQUIRE(Project.Library->Instantiate(*Source, Project.RockId, Top).IsOk());
    (void)Project.WritePrefab("Hill", *Source);
    const TUniquePtr<MWorld> OtherWorld = MWorld::Create();
    MTransactions OtherHistory(*OtherWorld, Project.Types);
    MSceneDocument Other(OtherHistory, Project.Types, Project.Content, Project.Library);
    REQUIRE(Other.Open(Project.GetPrefabFile("Hill")).IsOk());
    Project.Other = &Other;
    const auto GetOtherTint = [&OtherWorld]()
    {
        return OtherWorld->FindEntity("Rock").GetComponent<FSpriteComponent>().Tint;
    };

    Changed.EditComponent<FSpriteComponent>().Tint = MAuthoringTestProject::Red;
    REQUIRE(Project.Run(FString::Format("prefab.apply --entity=#{}", Changed.GetNumber())).IsOk());
    CHECK(GetOtherTint() == MAuthoringTestProject::Red);
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(GetOtherTint() == MAuthoringTestProject::Gray);

    // The rock itself saved as a document, as from its own tab
    REQUIRE(Other.Open(Project.GetPrefabFile("Rock")).IsOk());
    OtherWorld->FindEntity("Rock").EditComponent<FSpriteComponent>().Size = FVector2(5.0f, 5.0f);
    REQUIRE(Project.Run("file.saveAll").IsOk());
    CHECK(Changed.GetComponent<FSpriteComponent>().Size == FVector2(5.0f, 5.0f));
    CHECK(Changed.GetComponent<FSpriteComponent>().Tint == MAuthoringTestProject::Red);
}
