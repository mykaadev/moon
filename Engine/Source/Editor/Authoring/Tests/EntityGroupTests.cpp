#include "EntityGroupTestTypes.h"
#include "MAuthoringTestProject.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Components/CTransformComponent.h"

// Gives an entity of the open scene a place
static FEntity AddAt(MAuthoringTestProject& Project, FStringView Name, const FVector& Location)
{
    const FEntity Entity = MAuthoringTestProject::AddSprite(*Project.World, Name, MAuthoringTestProject::Gray);
    Entity.EditComponent<CTransformComponent>().Local.Location = Location;
    Project.World->RefreshTransforms();
    return Entity;
}

TEST_CASE("A group holds its entities where they were, and one undo takes it back")
{
    MAuthoringTestProject Project;
    const FEntity A = AddAt(Project, "A", FVector(100.0f, 0.0f, 0.0f));
    const FEntity B = AddAt(Project, "B", FVector(300.0f, 50.0f, 0.0f));
    const TResult<FCommandResult> Grouped = Project.Run("entity.group --entities=A,B");
    REQUIRE(Grouped.IsOk());
    const FEntity Group = A.GetParent();
    REQUIRE(Group.IsValid());
    CHECK(Group.GetName() == "Group");
    CHECK(B.GetParent() == Group);
    CHECK(Group.ComputeWorldTransform().Location == FVector(100.0f, 0.0f, 0.0f));
    CHECK(B.ComputeWorldTransform().Location == FVector(300.0f, 50.0f, 0.0f));

    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(!Project.World->FindEntity("A").GetParent().IsValid());
    CHECK(!Project.World->FindEntity("Group").IsValid());
}

TEST_CASE("Duplicate copies a group with its instances whole and with what stands under them")
{
    MAuthoringTestProject Project;
    const FEntity Rock = Project.Place("Rock");
    const FEntity Moss = AddAt(Project, "Moss", FVector(0.0f, 0.0f, 0.0f));
    REQUIRE(Moss.SetParent(Rock.GetChildren()[0]));
    REQUIRE(Project.Run(FString::Format("entity.group --entities={}", LWorldCommandsLibrary::GetReference(Rock))).IsOk());
    REQUIRE(Project.Run("entity.duplicate Group").IsOk());
    const TArray<FEntity> Rocks = Project.World->FindEntity("Group 2").GetChildren();
    REQUIRE(Rocks.Num() == 1);
    CHECK(SPrefabLibrarySubsystem::GetInstanceEntities(Rocks[0]).Num() == 2);
    const TArray<FEntity> Crystals = Rocks[0].GetChildren();
    REQUIRE(Crystals.Num() == 1);
    REQUIRE(Crystals[0].GetChildren().Num() == 1);
    CHECK(Crystals[0].GetChildren()[0].GetName() == "Moss");
    CHECK(Moss.GetParent() == Rock.GetChildren()[0]);
}

TEST_CASE("The order of behaviors stays when the scene opens again, and an instance keeps the order of its prefab")
{
    MAuthoringTestProject Project;
    Project.Types.Register<BGroupTestFirstBehavior>();
    Project.Types.Register<BGroupTestSecondBehavior>();
    const auto IsSecondFirst = [&Project](FStringView Name)
    {
        return dynamic_cast<const BGroupTestSecondBehavior*>(Project.World->FindEntity(Name).GetBehaviors()[0]) != nullptr;
    };
    const FEntity A = AddAt(Project, "A", FVector(0.0f, 0.0f, 0.0f));
    A.AddBehavior<BGroupTestFirstBehavior>();
    A.AddBehavior<BGroupTestSecondBehavior>();
    REQUIRE(Project.Run("component.move --entity=A --component=GroupTestSecond --to=up").IsOk());
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    Project.Reopen();
    CHECK(IsSecondFirst("A"));

    // A prefab with the second one first gives its instances that order
    const TUniquePtr<MWorld> Source = MWorld::Create();
    const FEntity Fan = MAuthoringTestProject::AddSprite(*Source, "Fan", MAuthoringTestProject::Gray);
    Fan.AddBehavior<BGroupTestSecondBehavior>();
    Fan.AddBehavior<BGroupTestFirstBehavior>();
    (void)Project.WritePrefab("Fan", *Source);
    Project.ReadContentAgain();
    const FEntity Placed = Project.Place("Fan");
    REQUIRE(Placed.IsValid());
    CHECK(IsSecondFirst("Fan"));

    // Its file cannot hold another order, so the move is refused; what the instance added moves
    const TResult<FCommandResult> Refused = Project.Run("component.move --entity=Fan --component=GroupTestFirst --to=up");
    REQUIRE(Refused.IsError());
    CHECK(Refused.GetError().Message.Contains("comes from the prefab"));
    CHECK(IsSecondFirst("Fan"));
    REQUIRE(Project.Run("component.add --entity=Fan --component=GroupTestFirst").IsOk());
    REQUIRE(Project.Run("component.add --entity=Fan --component=GroupTestSecond").IsOk());
    CHECK(Project.Run("component.move --entity=Fan --component=GroupTestFirst-2 --to=up").IsError());
    REQUIRE(Project.Run("component.move --entity=Fan --component=GroupTestSecond-2 --to=up").IsOk());
    REQUIRE(Project.Run("file.saveAll").IsOk());
    Project.Reopen();
    const TArray<BBehavior*> Behaviors = Project.World->FindEntity("Fan").GetBehaviors();
    REQUIRE(Behaviors.Num() == 4);
    CHECK(dynamic_cast<const BGroupTestSecondBehavior*>(Behaviors[2]) != nullptr);
    CHECK(dynamic_cast<const BGroupTestFirstBehavior*>(Behaviors[3]) != nullptr);
}
