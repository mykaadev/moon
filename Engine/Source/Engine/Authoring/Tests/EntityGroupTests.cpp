#include "MAuthoringTestProject.h"
#include "World/MBehavior.h"

// Two behaviors whose order a test changes
class MGroupTestFirst final : public MBehavior
{
public: // Variables
    /** A value */
    MPROPERTY(EditAnywhere)
    float Rate = 1.0f;
};

class MGroupTestSecond final : public MBehavior
{
public: // Variables
    /** A value */
    MPROPERTY(EditAnywhere)
    float Rate = 1.0f;
};

// Gives an entity of the open scene a place
static MEntity AddAt(MAuthoringTestProject& Project, FStringView Name, const FVector& Location)
{
    const MEntity Entity = MAuthoringTestProject::AddSprite(*Project.World, Name, MAuthoringTestProject::Gray);
    Entity.EditComponent<FTransformComponent>().Local.Location = Location;
    Project.World->RefreshTransforms();
    return Entity;
}

TEST_CASE("A group holds its entities where they were, and one undo takes it back")
{
    MAuthoringTestProject Project;
    const MEntity A = AddAt(Project, "A", FVector(100.0f, 0.0f, 0.0f));
    const MEntity B = AddAt(Project, "B", FVector(300.0f, 50.0f, 0.0f));
    const TResult<FCommandResult> Grouped = Project.Run("entity.group --entities=A,B");
    REQUIRE(Grouped.IsOk());
    const MEntity Group = A.GetParent();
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
    const MEntity A = AddAt(Project, "A", FVector(100.0f, 0.0f, 0.0f));
    REQUIRE(Project.Run("entity.group --entities=A").IsOk());
    REQUIRE(Project.Run("entity.ungroup Group").IsOk());
    CHECK(!A.GetParent().IsValid());
    CHECK(A.ComputeWorldTransform().Location == FVector(100.0f, 0.0f, 0.0f));
    CHECK(!Project.World->FindEntity("Group").IsValid());
    CHECK(Project.Run("entity.ungroup A").IsError());

    const MEntity B = AddAt(Project, "B", FVector(0.0f, 0.0f, 0.0f));
    REQUIRE(B.SetParent(A));
    const TResult<FCommandResult> Kept = Project.Run("entity.ungroup A");
    REQUIRE(Kept.IsError());
    CHECK(Kept.GetError().Message.Contains("not only a group"));
    CHECK(B.GetParent() == A);
}

TEST_CASE("A child that is chosen with its parent is duplicated once")
{
    MAuthoringTestProject Project;
    const MEntity A = AddAt(Project, "A", FVector(0.0f, 0.0f, 0.0f));
    const MEntity B = AddAt(Project, "B", FVector(0.0f, 0.0f, 0.0f));
    REQUIRE(B.SetParent(A));
    REQUIRE(Project.Run("entity.duplicate --entities=A,B").IsOk());
    CHECK(FScene::GetObjectEntities(*Project.World).Num() == 4);
    CHECK(A.GetChildren().Num() == 1);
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
    const MEntity A = AddAt(Project, "A", FVector(0.0f, 0.0f, 0.0f));
    const MEntity B = AddAt(Project, "B", FVector(0.0f, 0.0f, 0.0f));
    CHECK(Project.Run("component.paste --entity=B --component=Sprite").IsError());
    A.EditComponent<FSpriteComponent>().Tint = MAuthoringTestProject::Red;
    REQUIRE(Project.Run("component.copy --entity=A --component=Sprite").IsOk());
    REQUIRE(Project.Run("component.paste --entity=B --component=Sprite").IsOk());
    CHECK(B.GetComponent<FSpriteComponent>().Tint == MAuthoringTestProject::Red);
    CHECK(Project.Run("component.paste --entity=B --component=Transform").IsError());

    REQUIRE(Project.Run("component.reset --entity=B --component=Sprite").IsOk());
    const FSpriteComponent Defaults;
    CHECK(B.GetComponent<FSpriteComponent>().Tint == Defaults.Tint);
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(Project.World->FindEntity("B").GetComponent<FSpriteComponent>().Tint == MAuthoringTestProject::Red);

    const MEntity Rock = Project.Place("Rock");
    Rock.EditComponent<FSpriteComponent>().Tint = MAuthoringTestProject::Red;
    REQUIRE(Project.Run(FString::Format("component.reset --entity={} --component=Sprite", FWorldCommands::GetReference(Rock))).IsOk());
    CHECK(Rock.GetComponent<FSpriteComponent>().Tint == MAuthoringTestProject::Gray);
}

TEST_CASE("An inner entity of an instance cannot be grouped")
{
    MAuthoringTestProject Project;
    const MEntity Rock = Project.Place("Rock");
    const MEntity Crystal = Rock.GetChildren()[0];
    CHECK(Project.Run(FString::Format("entity.group --entities={}", FWorldCommands::GetReference(Crystal))).IsError());
    CHECK(Crystal.GetParent() == Rock);
}

TEST_CASE("A behavior runs earlier or later than the others, and undo puts it back")
{
    MAuthoringTestProject Project;
    Project.Types.Register<MGroupTestFirst>();
    Project.Types.Register<MGroupTestSecond>();
    const MEntity A = AddAt(Project, "A", FVector(0.0f, 0.0f, 0.0f));
    A.AddBehavior<MGroupTestFirst>();
    const MBehavior* const Second = &A.AddBehavior<MGroupTestSecond>();
    CHECK(Project.Run("component.move --entity=A --component=GroupTestSecond --to=down").IsError());
    CHECK(Project.Run("component.move --entity=A --component=Sprite --to=up").IsError());
    REQUIRE(Project.Run("component.move --entity=A --component=GroupTestSecond --to=up").IsOk());
    CHECK(A.GetBehaviors()[0] == Second);
    REQUIRE(Project.Transactions.Undo().IsOk());
    const MEntity Back = Project.World->FindEntity("A");
    CHECK(dynamic_cast<const MGroupTestFirst*>(Back.GetBehaviors()[0]) != nullptr);
    REQUIRE(Project.Transactions.Redo().IsOk());
    CHECK(dynamic_cast<const MGroupTestSecond*>(Back.GetBehaviors()[0]) != nullptr);
}
