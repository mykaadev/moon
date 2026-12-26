
#include "World/Components/CSpriteComponent.h"
#include "MAuthoringTestProject.h"

// Each entity's object text in a scene and each file of its prefab Rock
struct FApplyState final
{
    /** Constructor */
    explicit FApplyState(const MAuthoringTestProject& Project)
    {
        for (const FEntity Entity : Project.World->GetAuthoredEntities())
        {
            Entities.Add(Entity.GetId(), LSceneLibrary::WriteEntity(Entity, Project.Types));
        }
        for (const FString& File : *LFileSystemLibrary::ListFiles(MAuthoringTestProject::GetEntities(Project.GetPrefabFile("Rock"))))
        {
            Files.Add(File, *LFileSystemLibrary::ReadTextFile(File));
        }
    }

    [[nodiscard]] bool operator==(const FApplyState& Other) const = default;

    /** The values of each entity, by its id */
    TMap<FEntityId, FString> Entities;

    /** The text of each entity file of the prefab, by its path */
    TMap<FString, FString> Files;
};

TEST_CASE("One undo takes an applied change back from the prefab and every copy, and redo applies it again")
{
    MAuthoringTestProject Project;
    const FEntity Changed = Project.Place("Rock");
    const FEntity Follower = Project.Place("Rock");
    const FEntity Own = Project.Place("Rock");
    Own.EditComponent<CSpriteComponent>().Tint = MAuthoringTestProject::Red;
    Own.EditComponent<CSpriteComponent>().Size = FVector2(7.0f, 7.0f);
    Changed.EditComponent<CSpriteComponent>().Tint = MAuthoringTestProject::Red;
    const FEntity ChangedCrystal = SPrefabLibrarySubsystem::GetInstanceEntities(Changed)[1];
    ChangedCrystal.EditComponent<CSpriteComponent>().Size = FVector2(3.0f, 3.0f);
    ChangedCrystal.SetName("Big Crystal");
    const FApplyState Before(Project);
    const int32 Done = Project.Transactions.GetDoneCount();

    REQUIRE(Project.Run(FString::Format("prefab.apply --entity=#{}", Changed.GetNumber())).IsOk());
    const FApplyState After(Project);
    const FEntity FollowerCrystal = SPrefabLibrarySubsystem::GetInstanceEntities(Follower)[1];
    CHECK(Follower.GetComponent<CSpriteComponent>().Tint == MAuthoringTestProject::Red);
    CHECK(FollowerCrystal.GetComponent<CSpriteComponent>().Size == FVector2(3.0f, 3.0f));
    CHECK(FollowerCrystal.GetName() == "Big Crystal");
    CHECK(Own.GetComponent<CSpriteComponent>().Size == FVector2(7.0f, 7.0f));
    CHECK(After.Files != Before.Files);
    CHECK(Project.Transactions.GetDoneCount() == Done + 1);

    (void)Project.Transactions.Undo();
    CHECK(FApplyState(Project) == Before);
    CHECK(Project.Library->FindPath(Project.RockId, "").GetComponent<CSpriteComponent>().Tint == MAuthoringTestProject::Gray);
    (void)Project.Transactions.Redo();
    CHECK(FApplyState(Project) == After);
    CHECK(Project.Library->FindPath(Project.RockId, "").GetComponent<CSpriteComponent>().Tint == MAuthoringTestProject::Red);
    (void)Project.Transactions.Undo();
    CHECK(FApplyState(Project) == Before);
}

TEST_CASE("Undoing an apply is refused when the prefab's files changed since, and changes nothing")
{
    MAuthoringTestProject Project;
    const FEntity Changed = Project.Place("Rock");
    (void)Project.Place("Rock");
    Changed.EditComponent<CSpriteComponent>().Tint = MAuthoringTestProject::Red;
    REQUIRE(Project.Run(FString::Format("prefab.apply --entity=#{} --path=Sprite.Tint", Changed.GetNumber())).IsOk());

    // Another program edits the prefab after the apply
    const FString RockFile = Project.GetPrefabFile("Rock");
    const FEntityId RootId = Project.Library->FindPath(Project.RockId, "").GetId();
    const FString Edited = MAuthoringTestProject::ReadObject(RockFile, RootId).Replace("Tint = \"#FF0000FF\"", "Tint = \"#00FF00FF\"");
    MAuthoringTestProject::WriteObject(RockFile, RootId, Edited);
    const FApplyState State(Project);
    const int32 Done = Project.Transactions.GetDoneCount();
    (void)Project.Transactions.Undo();
    CHECK(FApplyState(Project) == State);
    CHECK(Project.Transactions.GetDoneCount() == Done);
}

TEST_CASE("A prefab is not placed or pasted in itself, nor in a prefab that it holds at any depth")
{
    MAuthoringTestProject Project;
    const auto WriteHolder = [&Project](FStringView Name, FAssetId Held)
    {
        const TUniquePtr<MWorld> Source = MWorld::Create();
        const FEntity Top = MAuthoringTestProject::AddSprite(*Source, Name, MAuthoringTestProject::Gray);
        REQUIRE(Project.Library->Instantiate(*Source, Held, Top).IsOk());
        const FAssetId Id = Project.WritePrefab(Name, *Source);
        Project.ReadContentAgain();
        return Id;
    };
    (void)WriteHolder("Range", WriteHolder("Hill", Project.RockId));
    const TUniquePtr<MWorld> Plain = MWorld::Create();
    (void)MAuthoringTestProject::AddSprite(*Plain, "Cliff", MAuthoringTestProject::Gray);
    (void)Project.WritePrefab("Cliff", *Plain);
    Project.ReadContentAgain();

    // Copied in a scene, which can hold them all
    const FEntity Range = Project.Place("Range");
    REQUIRE(Project.Run(FString::Format("edit.copy --entities=#{}", Range.GetNumber())).IsOk());
    REQUIRE(Project.Run("edit.paste").IsOk());

    REQUIRE(Project.Run("prefab.edit Rock --discard").IsOk());
    const int32 Count = Project.World->GetAuthoredEntities().Num();
    const int32 Done = Project.Transactions.GetDoneCount();
    for (const FStringView Line : {"prefab.place Rock", "prefab.place Hill", "prefab.place Range", "edit.paste"})
    {
        INFO(Line);
        const TResult<FCommandResult> Placed = Project.Run(Line);
        REQUIRE(Placed.IsError());
        CHECK(Placed.GetError().Message.Contains("a prefab cannot contain itself"));
        CHECK(Project.World->GetAuthoredEntities().Num() == Count);
    }
    CHECK(Project.Transactions.GetDoneCount() == Done);

    // Cliff holds it only in its own tab, which is not saved yet
    const TUniquePtr<MWorld> OtherWorld = MWorld::Create();
    MTransactions OtherHistory(*OtherWorld, Project.Types);
    MSceneDocument Other(OtherHistory, Project.Types, Project.Content, Project.Library);
    REQUIRE(Other.Open(Project.GetPrefabFile("Cliff")).IsOk());
    REQUIRE(Project.Library->Instantiate(*OtherWorld, Project.RockId, OtherWorld->FindEntity("Cliff")).IsOk());
    Project.Other = &Other;
    const TResult<FCommandResult> Placed = Project.Run("prefab.place Cliff");
    REQUIRE(Placed.IsError());
    CHECK(Placed.GetError().Message.Contains("a prefab cannot contain itself"));

    // The other way round is no circle
    REQUIRE(Project.Run("prefab.edit Range").IsOk());
    CHECK(Project.Run("prefab.place Rock").IsOk());
    CHECK(Project.Run("prefab.place Hill").IsOk());
}

TEST_CASE("The instances in another open document follow an applied change, its undo and a saved prefab")
{
    MAuthoringTestProject Project;
    const FEntity Changed = Project.Place("Rock");
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());

    // The prefab Hill, which holds a rock, is open beside the scene
    const TUniquePtr<MWorld> Source = MWorld::Create();
    const FEntity Top = MAuthoringTestProject::AddSprite(*Source, "Hill", MAuthoringTestProject::Gray);
    REQUIRE(Project.Library->Instantiate(*Source, Project.RockId, Top).IsOk());
    (void)Project.WritePrefab("Hill", *Source);
    const TUniquePtr<MWorld> OtherWorld = MWorld::Create();
    MTransactions OtherHistory(*OtherWorld, Project.Types);
    MSceneDocument Other(OtherHistory, Project.Types, Project.Content, Project.Library);
    REQUIRE(Other.Open(Project.GetPrefabFile("Hill")).IsOk());
    Project.Other = &Other;
    const auto GetOtherTint = [&OtherWorld]()
    {
        return OtherWorld->FindEntity("Rock").GetComponent<CSpriteComponent>().Tint;
    };

    Changed.EditComponent<CSpriteComponent>().Tint = MAuthoringTestProject::Red;
    REQUIRE(Project.Run(FString::Format("prefab.apply --entity=#{}", Changed.GetNumber())).IsOk());
    CHECK(GetOtherTint() == MAuthoringTestProject::Red);
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(GetOtherTint() == MAuthoringTestProject::Gray);

    // The rock itself saved as a document, as from its own tab
    REQUIRE(Other.Open(Project.GetPrefabFile("Rock")).IsOk());
    OtherWorld->FindEntity("Rock").EditComponent<CSpriteComponent>().Size = FVector2(5.0f, 5.0f);
    REQUIRE(Project.Run("file.saveAll").IsOk());
    CHECK(Changed.GetComponent<CSpriteComponent>().Size == FVector2(5.0f, 5.0f));
    CHECK(Changed.GetComponent<CSpriteComponent>().Tint == MAuthoringTestProject::Red);
}
