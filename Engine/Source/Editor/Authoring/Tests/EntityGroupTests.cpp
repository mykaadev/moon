#include "EntityGroupTestTypes.h"
#include "MAuthoringTestProject.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Components/CSpriteComponent.h"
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

TEST_CASE("Ungroup takes the children out where they are, and keeps an entity that does more")
{
    MAuthoringTestProject Project;
    const FEntity A = AddAt(Project, "A", FVector(100.0f, 0.0f, 0.0f));
    REQUIRE(Project.Run("entity.group --entities=A").IsOk());
    REQUIRE(Project.Run("entity.ungroup Group").IsOk());
    CHECK(!A.GetParent().IsValid());
    CHECK(A.ComputeWorldTransform().Location == FVector(100.0f, 0.0f, 0.0f));
    CHECK(!Project.World->FindEntity("Group").IsValid());
    CHECK(Project.Run("entity.ungroup A").IsError());

    const FEntity B = AddAt(Project, "B", FVector(0.0f, 0.0f, 0.0f));
    REQUIRE(B.SetParent(A));
    const TResult<FCommandResult> Kept = Project.Run("entity.ungroup A");
    REQUIRE(Kept.IsError());
    CHECK(Kept.GetError().Message.Contains("not only a group"));
    CHECK(B.GetParent() == A);
}

TEST_CASE("A child that is chosen with its parent is duplicated once")
{
    MAuthoringTestProject Project;
    const FEntity A = AddAt(Project, "A", FVector(0.0f, 0.0f, 0.0f));
    const FEntity B = AddAt(Project, "B", FVector(0.0f, 0.0f, 0.0f));
    REQUIRE(B.SetParent(A));
    REQUIRE(Project.Run("entity.duplicate --entities=A,B").IsOk());
    CHECK(LSceneLibrary::GetObjectEntities(*Project.World).Num() == 5);
    CHECK(A.GetChildren().Num() == 1);
    const TArray<FEntity> Children = Project.World->FindEntity("A 2").GetChildren();
    REQUIRE(Children.Num() == 1);
    CHECK(Children[0].GetName() == "B");
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(LSceneLibrary::GetObjectEntities(*Project.World).Num() == 3);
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

TEST_CASE("Duplicate makes nothing when an instance in the group has no prefab any more")
{
    MAuthoringTestProject Project;
    const FEntity Rock = Project.Place("Rock");
    REQUIRE(Project.Run(FString::Format("entity.group --entities={}", LWorldCommandsLibrary::GetReference(Rock))).IsOk());
    const int32 Count = Project.World->GetAuthoredEntities().Num();
    Project.HidePrefab("Rock", true);
    CHECK(Project.Run("entity.duplicate Group").IsError());
    CHECK(Project.World->GetAuthoredEntities().Num() == Count);
}

TEST_CASE("The reference of an entity leads back to it whatever its name is, also in a list")
{
    MAuthoringTestProject Project;
    const FEntity Camera = AddAt(Project, "Camera", FVector(0.0f, 0.0f, 0.0f));
    AddAt(Project, "Lamp", FVector(0.0f, 0.0f, 0.0f));
    AddAt(Project, "red", FVector(0.0f, 0.0f, 0.0f));
    CHECK(LWorldCommandsLibrary::GetReference(Camera) == "Camera");
    TArray<FString> References;
    for (const FString& Name : {FString::Format("#{}", Camera.GetNumber()), FString("Lamp, red"), FString(" Edge ")})
    {
        const FEntity Named = AddAt(Project, Name, FVector(0.0f, 0.0f, 0.0f));
        References.Add(LWorldCommandsLibrary::GetReference(Named));
        const TResult<FEntity> Found = LWorldCommandsLibrary::FindEntity(*Project.World, References.Last());
        REQUIRE(Found.IsOk());
        CHECK(*Found == Named);
    }
    REQUIRE(Project.Run(FString::Format("entity.delete --entities={}", FString::Join(References, ","))).IsOk());
    CHECK(Project.World->FindEntity("Camera").IsValid());
    CHECK(Project.World->FindEntity("Lamp").IsValid());
    CHECK(Project.World->FindEntity("red").IsValid());
    CHECK(!Project.World->FindEntity("Lamp, red").IsValid());
    CHECK(!Project.World->FindEntity(" Edge ").IsValid());
}

TEST_CASE("The references of many entities are those of each, also with equal, odd and missing names")
{
    MAuthoringTestProject Project;
    TArray<FEntity> Entities;
    for (const FStringView Name : {"Lamp", "Camera", "Lamp", "#1", "Lamp, red", " Edge ", "", "", "Lamp"})
    {
        Entities.Add(AddAt(Project, Name, FVector(0.0f, 0.0f, 0.0f)));
    }
    Entities.Add(FEntity());
    Entities.Add(Entities[1]);
    const TArray<FString> References = LWorldCommandsLibrary::GetReferences(Entities);
    REQUIRE(References.Num() == Entities.Num());
    int32 Lamps = 0;
    for (int32 Index = 0; Index < Entities.Num(); ++Index)
    {
        CHECK(References[Index] == LWorldCommandsLibrary::GetReference(Entities[Index]));
        Lamps += References[Index] == "Lamp" ? 1 : 0;
    }
    CHECK(Lamps == 1);
    CHECK(References[1] == "Camera");
    CHECK(References[3] == FString::Format("#{}", Entities[3].GetNumber()));
    CHECK(References[9].IsEmpty());
    CHECK(References[10] == "Camera");

    // Some of the entities with a name, and not the first of them
    const TArray<FEntity> Some = {Entities[2]};
    CHECK(LWorldCommandsLibrary::GetReferences(Some)[0] == LWorldCommandsLibrary::GetReference(Entities[2]));
    CHECK(LWorldCommandsLibrary::GetReferences({}).IsEmpty());
}

TEST_CASE("Many entities are found as each alone is, also by equal, odd, missing and doubled names")
{
    MAuthoringTestProject Project;
    TArray<FEntity> Entities;
    for (const FStringView Name : {"Lamp", "Camera", "Lamp", "#1", " Edge ", "Lamp"})
    {
        Entities.Add(AddAt(Project, Name, FVector(0.0f, 0.0f, 0.0f)));
    }
    const FString Number = FString::Format("#{}", Entities[2].GetNumber());
    const TArray<FStringView> References = {"Camera", "Lamp", "Nowhere", Number, "#1", "#x", "#", "", " Edge ", "camera", "Lamp", "Nowhere"};
    const TArray<TResult<FEntity>> Found = LWorldCommandsLibrary::FindEntities(*Project.World, References);
    REQUIRE(Found.Num() == References.Num());
    for (int32 Index = 0; Index < References.Num(); ++Index)
    {
        const TResult<FEntity> Alone = LWorldCommandsLibrary::FindEntity(*Project.World, References[Index]);
        REQUIRE(Found[Index].IsOk() == Alone.IsOk());
        if (Alone.IsOk())
        {
            CHECK(*Found[Index] == *Alone);
        }
        else
        {
            CHECK(Found[Index].GetError().Message == Alone.GetError().Message);
        }
    }
    CHECK(*Found[0] == Entities[1]);
    CHECK(*Found[3] == Entities[2]);
    CHECK(Found[2].GetError().Message == "No entity is named 'Nowhere'.");
    CHECK(LWorldCommandsLibrary::FindEntities(*Project.World, {}).IsEmpty());
}

TEST_CASE("A list of entities takes each once, and the first name that is missing stops it")
{
    MAuthoringTestProject Project;
    const FEntity A = AddAt(Project, "A", FVector(0.0f, 0.0f, 0.0f));
    const FEntity B = AddAt(Project, "B", FVector(0.0f, 0.0f, 0.0f));
    const TResult<FCommandResult> Missing = Project.Run("entity.delete --entities=A,Gone,Lost");
    REQUIRE(Missing.IsError());
    CHECK(Missing.GetError().Message == "No entity is named 'Gone'.");
    CHECK(A.IsValid());
    for (const char* Line : {"entity.delete --entities=", "entity.delete --entities=,", "entity.duplicate --entities= , "})
    {
        CAPTURE(Line);
        CHECK(Project.Run(Line).IsError());
        CHECK(A.IsValid());
    }

    const TResult<FCommandResult> Deleted =
        Project.Run(FString::Format("entity.delete --entities=B, A,B,#{}", A.GetNumber()));
    REQUIRE(Deleted.IsOk());
    CHECK(Deleted->Message == "Deleted 2 entities.");
    CHECK(!A.IsValid());
    CHECK(!B.IsValid());
}

TEST_CASE("Cut entities come back with paste")
{
    MAuthoringTestProject Project;
    AddAt(Project, "A", FVector(0.0f, 0.0f, 0.0f));
    REQUIRE(Project.Run("edit.cut --entities=A").IsOk());
    CHECK(!Project.World->FindEntity("A").IsValid());
    REQUIRE(Project.Run("edit.paste").IsOk());
    CHECK(Project.World->FindEntity("A").IsValid());
}

TEST_CASE("The values of a component go to another of its kind, and reset to the defaults or the prefab's")
{
    MAuthoringTestProject Project;
    const FEntity A = AddAt(Project, "A", FVector(0.0f, 0.0f, 0.0f));
    const FEntity B = AddAt(Project, "B", FVector(0.0f, 0.0f, 0.0f));
    CHECK(Project.Run("component.paste --entity=B --component=Sprite").IsError());
    A.EditComponent<CSpriteComponent>().Tint = MAuthoringTestProject::Red;
    REQUIRE(Project.Run("component.copy --entity=A --component=Sprite").IsOk());
    REQUIRE(Project.Run("component.paste --entity=B --component=Sprite").IsOk());
    CHECK(B.GetComponent<CSpriteComponent>().Tint == MAuthoringTestProject::Red);
    CHECK(Project.Run("component.paste --entity=B --component=Transform").IsError());

    REQUIRE(Project.Run("component.reset --entity=B --component=Sprite").IsOk());
    const CSpriteComponent Defaults;
    CHECK(B.GetComponent<CSpriteComponent>().Tint == Defaults.Tint);
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(Project.World->FindEntity("B").GetComponent<CSpriteComponent>().Tint == MAuthoringTestProject::Red);

    const FEntity Rock = Project.Place("Rock");
    Rock.EditComponent<CSpriteComponent>().Tint = MAuthoringTestProject::Red;
    REQUIRE(Project.Run(FString::Format("component.reset --entity={} --component=Sprite", LWorldCommandsLibrary::GetReference(Rock))).IsOk());
    CHECK(Rock.GetComponent<CSpriteComponent>().Tint == MAuthoringTestProject::Gray);
}

TEST_CASE("An inner entity of an instance cannot be grouped")
{
    MAuthoringTestProject Project;
    const FEntity Rock = Project.Place("Rock");
    const FEntity Crystal = Rock.GetChildren()[0];
    CHECK(Project.Run(FString::Format("entity.group --entities={}", LWorldCommandsLibrary::GetReference(Crystal))).IsError());
    CHECK(Crystal.GetParent() == Rock);
}

TEST_CASE("A behavior runs earlier or later than the others, and undo puts it back")
{
    MAuthoringTestProject Project;
    Project.Types.Register<BGroupTestFirstBehavior>();
    Project.Types.Register<BGroupTestSecondBehavior>();
    const FEntity A = AddAt(Project, "A", FVector(0.0f, 0.0f, 0.0f));
    A.AddBehavior<BGroupTestFirstBehavior>();
    const BBehavior* const Second = &A.AddBehavior<BGroupTestSecondBehavior>();
    CHECK(Project.Run("component.move --entity=A --component=GroupTestSecond --to=down").IsError());
    CHECK(Project.Run("component.move --entity=A --component=Sprite --to=up").IsError());
    REQUIRE(Project.Run("component.move --entity=A --component=GroupTestSecond --to=up").IsOk());
    CHECK(A.GetBehaviors()[0] == Second);
    REQUIRE(Project.Transactions.Undo().IsOk());
    const FEntity Back = Project.World->FindEntity("A");
    CHECK(dynamic_cast<const BGroupTestFirstBehavior*>(Back.GetBehaviors()[0]) != nullptr);
    REQUIRE(Project.Transactions.Redo().IsOk());
    CHECK(dynamic_cast<const BGroupTestSecondBehavior*>(Back.GetBehaviors()[0]) != nullptr);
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
