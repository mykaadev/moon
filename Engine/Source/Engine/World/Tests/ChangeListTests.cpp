#include "Components/Data/Components.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// A component that change lists watch in the tests
struct FChangeTestA final
{
    /** A number to change */
    int32 Value = 0;
};

// A component that the tests' lists do not watch
struct FChangeTestB final
{
    /** A number to change */
    int32 Value = 0;
};

// What the change list tests share
class FChangeListTest final
{
public: // Functions
    FChangeListTest() = delete;

    /** The names of Entities, in order, so a failing check shows them */
    [[nodiscard]] static TArray<FString> NamesOf(const TArray<MEntity>& Entities)
    {
        TArray<FString> Names;
        for (const MEntity Entity : Entities)
        {
            Names.Add(Entity.IsValid() ? FString(Entity.GetName()) : FString("(gone)"));
        }
        return Names;
    }
};

// Moves an entity before the physics, as gameplay does
class MChangeTestMover final : public MSubsystem
{
public: // Functions
    /** Moves Target 10 along X */
    void OnFixedUpdate([[maybe_unused]] MWorld& World, [[maybe_unused]] float FixedDeltaTime) override
    {
        Target.EditComponent<FTransformComponent>().Local.Location.X += 10.0f;
    }

public: // Variables
    /** The entity moved each step */
    MEntity Target;
};

// Reads where an entity is in the world, in the physics' place in the step
class MChangeTestReader final : public MSubsystem
{
public: // Functions
    /** Keeps where Target is in the world now */
    void OnFixedUpdate([[maybe_unused]] MWorld& World, [[maybe_unused]] float FixedDeltaTime) override
    {
        Seen = Target.GetComponent<FTransformComponent>().World.Location;
    }

public: // Variables
    /** The entity read each step */
    MEntity Target;

    /** Where Target was in the world when it was read */
    FVector Seen;
};

TEST_CASE("The physics sees the world transforms of what gameplay moved before it, and blending still starts where the step began")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<FTransformComponent>();
    const MEntity Child = World->CreateEntity("Child");
    Child.AddComponent<FTransformComponent>().Local.Location = FVector(0.0f, 5.0f, 0.0f);
    Child.SetParent(Parent);
    World->AddSubsystem<MChangeTestMover>(ETickGroup::PrePhysics).Target = Parent;
    MChangeTestReader& Reader = World->AddSubsystem<MChangeTestReader>(ETickGroup::Physics);
    Reader.Target = Child;

    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Reader.Seen == FVector(10.0f, 5.0f, 0.0f));
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Reader.Seen == FVector(20.0f, 5.0f, 0.0f));
    CHECK(Child.GetComponent<FTransformComponent>().PreviousWorld.Location == FVector(10.0f, 5.0f, 0.0f));
    CHECK(Child.GetComponent<FTransformComponent>().World.Location == FVector(20.0f, 5.0f, 0.0f));
}

TEST_CASE("A change list starts with what has the components, then holds only what changed since it was taken")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity First = World->CreateEntity("First");
    First.AddComponent<FChangeTestA>();
    const MEntity Second = World->CreateEntity("Second");
    Second.AddComponent<FChangeTestA>();
    World->CreateEntity("Other").AddComponent<FChangeTestB>();

    const int32 List = World->WatchChanges<FChangeTestA>();
    CHECK(FChangeListTest::NamesOf(World->TakeChanges(List)) == TArray<FString>{"First", "Second"});
    CHECK(World->TakeChanges(List).IsEmpty());

    // Reading is no change; editing is, once however often
    CHECK(Second.GetComponent<FChangeTestA>().Value == 0);
    CHECK(Second.FindComponent<FChangeTestA>() != nullptr);
    World->Each<FChangeTestA>([](MEntity, const FChangeTestA&)
    {
    });
    CHECK(World->TakeChanges(List).IsEmpty());
    Second.EditComponent<FChangeTestA>().Value = 1;
    Second.EditComponent<FChangeTestA>().Value = 2;
    First.FindOrAddComponent<FChangeTestA>().Value = 3;
    CHECK(FChangeListTest::NamesOf(World->TakeChanges(List)) == TArray<FString>{"Second", "First"});
}

TEST_CASE("A change list hears adds, removes and destruction, and never of the types it does not watch")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const int32 List = World->WatchChanges<FChangeTestA>();
    const MEntity Added = World->CreateEntity("Added");
    Added.AddComponent<FChangeTestA>();
    const MEntity Removed = World->CreateEntity("Removed");
    Removed.AddComponent<FChangeTestA>();
    const MEntity Destroyed = World->CreateEntity("Destroyed");
    Destroyed.AddComponent<FChangeTestA>();
    const MEntity Other = World->CreateEntity("Other");
    Other.AddComponent<FChangeTestB>();
    (void)World->TakeChanges(List);

    Other.EditComponent<FChangeTestB>().Value = 5;
    Other.MarkChanged();
    CHECK(World->TakeChanges(List).IsEmpty());

    Removed.RemoveComponent<FChangeTestA>();
    Destroyed.Destroy();
    Added.EditComponent<FChangeTestA>().Value = 1;
    const TArray<MEntity> Changes = World->TakeChanges(List);
    REQUIRE(Changes.Num() == 3);
    CHECK(Changes[0] == Removed);
    CHECK_FALSE(Changes[0].HasComponent<FChangeTestA>());
    CHECK_FALSE(Changes[1].IsValid());
    CHECK(Changes[2] == Added);
}

TEST_CASE("A destroyed entity and the new one that takes its number are both listed")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const int32 List = World->WatchChanges<FChangeTestA>();
    const MEntity Old = World->CreateEntity("Old");
    Old.AddComponent<FChangeTestA>();
    Old.Destroy();
    const MEntity New = World->CreateEntity("New");
    New.AddComponent<FChangeTestA>();
    REQUIRE(New.GetNumber() != Old.GetNumber());

    const TArray<MEntity> Changes = World->TakeChanges(List);
    REQUIRE(Changes.Num() == 2);
    CHECK(Changes[0] == Old);
    CHECK_FALSE(Changes[0].IsValid());
    CHECK(Changes[1] == New);
}

TEST_CASE("Switching an entity off, moving it under another and marking it list it and everything under it")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<FChangeTestA>();
    const MEntity Child = World->CreateEntity("Child");
    Child.AddComponent<FChangeTestA>();
    Child.SetParent(Parent);
    const MEntity Grandchild = World->CreateEntity("Grandchild");
    Grandchild.AddComponent<FChangeTestA>();
    Grandchild.SetParent(Child);
    const MEntity Elsewhere = World->CreateEntity("Elsewhere");
    Elsewhere.AddComponent<FChangeTestA>();
    const int32 List = World->WatchChanges<FChangeTestA>();
    (void)World->TakeChanges(List);

    Parent.SetActive(false);
    CHECK(FChangeListTest::NamesOf(World->TakeChanges(List)) == TArray<FString>{"Parent", "Child", "Grandchild"});
    Parent.SetActive(false);
    CHECK(World->TakeChanges(List).IsEmpty());

    Child.SetParent(Elsewhere);
    CHECK(FChangeListTest::NamesOf(World->TakeChanges(List)) == TArray<FString>{"Child", "Grandchild"});

    Elsewhere.MarkChanged();
    CHECK(FChangeListTest::NamesOf(World->TakeChanges(List)) == TArray<FString>{"Elsewhere"});
}

TEST_CASE("Two change lists of the same type each hear every change")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Entity = World->CreateEntity("Entity");
    const int32 First = World->WatchChanges<FChangeTestA>();
    Entity.AddComponent<FChangeTestA>();
    const int32 Second = World->WatchChanges<FChangeTestA, FChangeTestB>();
    CHECK(World->TakeChanges(First).Num() == 1);
    CHECK(World->TakeChanges(Second).Num() == 1);
    Entity.AddComponent<FChangeTestB>();
    CHECK(World->TakeChanges(First).IsEmpty());
    CHECK(World->TakeChanges(Second).Num() == 1);
}

TEST_CASE("A world transform that the transform pass moves lists its transform")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<FTransformComponent>();
    const MEntity Child = World->CreateEntity("Child");
    Child.AddComponent<FTransformComponent>().Local.Location = FVector(10.0f, 0.0f, 0.0f);
    Child.SetParent(Parent);
    World->RefreshTransforms();
    const int32 List = World->WatchChanges<FTransformComponent>();
    (void)World->TakeChanges(List);

    Parent.EditComponent<FTransformComponent>().Local.Location = FVector(0.0f, 5.0f, 0.0f);
    World->RefreshTransforms();
    CHECK(Child.GetComponent<FTransformComponent>().World.Location == FVector(10.0f, 5.0f, 0.0f));
    CHECK(FChangeListTest::NamesOf(World->TakeChanges(List)) == TArray<FString>{"Parent", "Child"});
    World->RefreshTransforms();
    CHECK(World->TakeChanges(List).IsEmpty());
}

TEST_CASE("Moving one entity in a thousand recomputes and lists only it and what is under it")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    TArray<MEntity> Roots;
    for (int32 Index = 0; Index < 1000; ++Index)
    {
        const MEntity Root = World->CreateEntity(FString::Format("Root {}", Index));
        Root.AddComponent<FTransformComponent>().Local.Location = FVector(static_cast<float>(Index), 0.0f, 0.0f);
        Roots.Add(Root);
    }
    const MEntity Child = World->CreateEntity("Child");
    Child.AddComponent<FTransformComponent>().Local.Location = FVector(0.0f, 10.0f, 0.0f);
    Child.SetParent(Roots[500]);
    World->RefreshTransforms();
    const int32 List = World->WatchChanges<FTransformComponent>();
    (void)World->TakeChanges(List);

    Roots[500].EditComponent<FTransformComponent>().Local.Location.Z = 7.0f;
    World->RefreshTransforms();
    CHECK(FChangeListTest::NamesOf(World->TakeChanges(List)) == TArray<FString>{"Root 500", "Child"});
    CHECK(Child.GetComponent<FTransformComponent>().World.Location == FVector(500.0f, 10.0f, 7.0f));
    CHECK(Roots[499].GetComponent<FTransformComponent>().World.Location == FVector(499.0f, 0.0f, 0.0f));
    CHECK(!World->FindStaleTransform().IsValid());
}

TEST_CASE("A child listed before its parent still ends at its parent's new place")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<FTransformComponent>();
    const MEntity Child = World->CreateEntity("Child");
    Child.AddComponent<FTransformComponent>();
    Child.SetParent(Parent);
    World->RefreshTransforms();

    Child.EditComponent<FTransformComponent>().Local.Location = FVector(1.0f, 0.0f, 0.0f);
    Parent.EditComponent<FTransformComponent>().Local.Location = FVector(0.0f, 2.0f, 0.0f);
    World->RefreshTransforms();
    CHECK(Child.GetComponent<FTransformComponent>().World.Location == FVector(1.0f, 2.0f, 0.0f));

    // Detached, it hangs from nothing again
    Child.SetParent(MEntity());
    World->RefreshTransforms();
    CHECK(Child.GetComponent<FTransformComponent>().World.Location == FVector(1.0f, 0.0f, 0.0f));
    CHECK(!World->FindStaleTransform().IsValid());
}

TEST_CASE("Only what moved starts its blending again at the next step, and a still entity keeps blending from where it is")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Mover = World->CreateEntity("Mover");
    Mover.AddComponent<FTransformComponent>();
    const MEntity Still = World->CreateEntity("Still");
    Still.AddComponent<FTransformComponent>().Local.Location = FVector(5.0f, 0.0f, 0.0f);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Still.GetComponent<FTransformComponent>().PreviousWorld.Location == FVector(5.0f, 0.0f, 0.0f));

    Mover.EditComponent<FTransformComponent>().Local.Location = FVector(10.0f, 0.0f, 0.0f);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Mover.GetComponent<FTransformComponent>().PreviousWorld.Location == FVector(0.0f, 0.0f, 0.0f));
    CHECK(Mover.GetComponent<FTransformComponent>().World.Location == FVector(10.0f, 0.0f, 0.0f));

    // A step in which it stays put settles it, and so do later ones
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Mover.GetComponent<FTransformComponent>().PreviousWorld.Location == FVector(10.0f, 0.0f, 0.0f));
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Mover.GetComponent<FTransformComponent>().PreviousWorld.Location == FVector(10.0f, 0.0f, 0.0f));
    CHECK(Still.GetComponent<FTransformComponent>().PreviousWorld.Location == FVector(5.0f, 0.0f, 0.0f));
}

TEST_CASE("Moving the origin lists nothing and keeps every world transform equal to its local one")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<FTransformComponent>().Local.Location = FVector(1000.0f, 0.0f, 0.0f);
    const MEntity Child = World->CreateEntity("Child");
    Child.AddComponent<FTransformComponent>().Local.Location = FVector(10.0f, 0.0f, 0.0f);
    Child.SetParent(Parent);
    World->RefreshTransforms();
    const int32 List = World->WatchChanges<FTransformComponent>();
    (void)World->TakeChanges(List);

    World->ShiftOrigin(FVector(1000.0f, 0.0f, 0.0f));
    CHECK(World->TakeChanges(List).IsEmpty());
    CHECK(Parent.GetComponent<FTransformComponent>().World.Location == FVector(0.0f, 0.0f, 0.0f));
    CHECK(Child.GetComponent<FTransformComponent>().World.Location == FVector(10.0f, 0.0f, 0.0f));
    CHECK(Child.GetComponent<FTransformComponent>().PreviousWorld.Location == FVector(10.0f, 0.0f, 0.0f));
    CHECK(!World->FindStaleTransform().IsValid());
    World->RefreshTransforms();
    CHECK(World->TakeChanges(List).IsEmpty());
}

TEST_CASE("A transform written without Edit is found stale, and marking it brings it up to date")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Entity = World->CreateEntity("Entity");
    Entity.AddComponent<FTransformComponent>();
    World->RefreshTransforms();

    const_cast<FTransformComponent&>(Entity.GetComponent<FTransformComponent>()).Local.Location = FVector(3.0f, 0.0f, 0.0f);
    CHECK(World->FindStaleTransform() == Entity);

    // A refresh between two steps leaves it for the next step to report, also in Debug
    World->RefreshTransforms();
    CHECK(World->FindStaleTransform() == Entity);
    Entity.MarkChanged();
    World->RefreshTransforms();
    CHECK(!World->FindStaleTransform().IsValid());
}

TEST_CASE("Removing a parent's transform, then giving it one again, moves the children each time")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<FTransformComponent>().Local.Location = FVector(0.0f, 4.0f, 0.0f);
    const MEntity Child = World->CreateEntity("Child");
    Child.AddComponent<FTransformComponent>().Local.Location = FVector(1.0f, 0.0f, 0.0f);
    Child.SetParent(Parent);
    World->RefreshTransforms();
    CHECK(Child.GetComponent<FTransformComponent>().World.Location == FVector(1.0f, 4.0f, 0.0f));

    Parent.RemoveComponent<FTransformComponent>();
    World->RefreshTransforms();
    CHECK(Child.GetComponent<FTransformComponent>().World.Location == FVector(1.0f, 0.0f, 0.0f));

    Parent.AddComponent<FTransformComponent>().Local.Location = FVector(0.0f, 6.0f, 0.0f);
    World->RefreshTransforms();
    CHECK(Child.GetComponent<FTransformComponent>().World.Location == FVector(1.0f, 6.0f, 0.0f));
    CHECK(!World->FindStaleTransform().IsValid());
}

TEST_CASE("An entity that moves over several frames between steps restarts its blending once, at the next step")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Mover = World->CreateEntity("Mover");
    Mover.AddComponent<FTransformComponent>();
    World->FixedUpdate(1.0f / 60.0f);

    for (int32 Frame = 1; Frame <= 3; ++Frame)
    {
        Mover.EditComponent<FTransformComponent>().Local.Location = FVector(static_cast<float>(Frame), 0.0f, 0.0f);
        World->Update(1.0f / 180.0f);
        CHECK(Mover.GetComponent<FTransformComponent>().PreviousWorld.Location == FVector(0.0f, 0.0f, 0.0f));
    }
    CHECK(Mover.GetComponent<FTransformComponent>().bMoved);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Mover.GetComponent<FTransformComponent>().PreviousWorld.Location == FVector(3.0f, 0.0f, 0.0f));
    CHECK(!Mover.GetComponent<FTransformComponent>().bMoved);
}

TEST_CASE("A step marks as moved what moved in it, children of a moved parent too, and nothing that stayed still")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Parent = World->CreateEntity("Parent");
    const MEntity Child = World->CreateEntity("Child");
    const MEntity Still = World->CreateEntity("Still");
    Parent.AddComponent<FTransformComponent>();
    Child.AddComponent<FTransformComponent>().Local.Location = FVector(1.0f, 0.0f, 0.0f);
    Still.AddComponent<FTransformComponent>();
    Child.SetParent(Parent);
    World->FixedUpdate(1.0f / 60.0f);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(!Parent.GetComponent<FTransformComponent>().bMoved);
    CHECK(!Child.GetComponent<FTransformComponent>().bMoved);

    Parent.EditComponent<FTransformComponent>().Local.Location = FVector(0.0f, 2.0f, 0.0f);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Parent.GetComponent<FTransformComponent>().bMoved);
    CHECK(Child.GetComponent<FTransformComponent>().bMoved);
    CHECK(!Still.GetComponent<FTransformComponent>().bMoved);

    World->FixedUpdate(1.0f / 60.0f);
    CHECK(!Parent.GetComponent<FTransformComponent>().bMoved);
    CHECK(!Child.GetComponent<FTransformComponent>().bMoved);
}

TEST_CASE("An edit world counts as moved only what moved since its last update, tools' refreshes included")
{
    TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldType::Edit);
    const MEntity Mover = World->CreateEntity("Mover");
    Mover.AddComponent<FTransformComponent>();
    World->EditUpdate(1.0f / 60.0f);
    World->EditUpdate(1.0f / 60.0f);
    CHECK(!Mover.GetComponent<FTransformComponent>().bMoved);

    Mover.EditComponent<FTransformComponent>().Local.Location = FVector(4.0f, 0.0f, 0.0f);
    World->EditUpdate(1.0f / 60.0f);
    CHECK(Mover.GetComponent<FTransformComponent>().bMoved);
    CHECK(Mover.GetComponent<FTransformComponent>().PreviousWorld.Location == FVector(0.0f, 0.0f, 0.0f));

    World->EditUpdate(1.0f / 60.0f);
    CHECK(!Mover.GetComponent<FTransformComponent>().bMoved);
    CHECK(Mover.GetComponent<FTransformComponent>().PreviousWorld.Location == FVector(4.0f, 0.0f, 0.0f));

    // A tool that moves it and refreshes at once still shows it moved until the next update
    Mover.EditComponent<FTransformComponent>().Local.Location = FVector(5.0f, 0.0f, 0.0f);
    World->RefreshTransforms();
    CHECK(Mover.GetComponent<FTransformComponent>().bMoved);
    World->EditUpdate(1.0f / 60.0f);
    CHECK(!Mover.GetComponent<FTransformComponent>().bMoved);
}

// Moves its entity by Stride in each step, after everything else, as a camera does
class MLateTestMover final : public MBehavior
{
public: // Functions
    /** Constructor */
    MLateTestMover() { SetTickGroup(ETickGroup::Late); }

    void OnFixedUpdate(float) override { GetEntity().EditComponent<FTransformComponent>().Local.Location.X += Stride; }
    void OnUpdate(float) override { GetEntity().EditComponent<FTransformComponent>().Local.Location.Y += FrameStride; }

public: // Variables
    /** How far it goes in a fixed step, in centimeters */
    float Stride = 0.0f;

    /** How far it goes in a frame, in centimeters */
    float FrameStride = 0.0f;
};

TEST_CASE("What moves late in a step blends over that step, and shows in the frame it moved in")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Camera = World->CreateEntity("Camera");
    Camera.AddComponent<FTransformComponent>();
    MLateTestMover& Mover = Camera.AddBehavior<MLateTestMover>();
    World->FixedUpdate(1.0f / 60.0f);

    // Two steps in one frame: the picture is between the first and the second
    Mover.Stride = 10.0f;
    World->FixedUpdate(1.0f / 60.0f);
    World->FixedUpdate(1.0f / 60.0f);
    const FTransformComponent& Transform = Camera.GetComponent<FTransformComponent>();
    CHECK(Transform.PreviousWorld.Location.X == doctest::Approx(10.0f));
    CHECK(Transform.World.Location.X == doctest::Approx(20.0f));

    Mover.FrameStride = 5.0f;
    World->Update(1.0f / 60.0f, 0.5f);
    CHECK(Camera.GetComponent<FTransformComponent>().World.Location.Y == doctest::Approx(5.0f));
    CHECK(Camera.ComputeDrawnTransform().Location.X == doctest::Approx(15.0f));
}

TEST_CASE("A world place put under a turned and scaled parent comes back the same, and leaves the scale alone")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Parent = World->CreateEntity("Parent");
    FTransform Turned;
    Turned.Location = FVector(100.0f, 20.0f, -5.0f);
    Turned.Rotation = FRotator(10.0f, 70.0f, 0.0f).ToQuat();
    Turned.Scale = FVector(1.1f, 1.1f, 1.1f);
    Parent.AddComponent<FTransformComponent>().Local = Turned;
    const MEntity Child = World->CreateEntity("Child");
    const FVector Scale = FVector(0.7f, 1.3f, 2.1f);
    Child.AddComponent<FTransformComponent>().Local.Scale = Scale;
    REQUIRE(Child.SetParent(Parent));

    const FQuat Rotation = FRotator(0.0f, -30.0f, 0.0f).ToQuat();
    for (int32 Step = 0; Step < 600; ++Step)
    {
        Child.SetWorldPlace(FVector(static_cast<float>(Step), 50.0f, 7.0f), Rotation);
        World->FixedUpdate(1.0f / 60.0f);
    }
    CHECK(Child.GetComponent<FTransformComponent>().World.Location.Equals(FVector(599.0f, 50.0f, 7.0f), 0.01f));
    CHECK(Child.GetComponent<FTransformComponent>().World.Rotation.Equals(Rotation, 0.001f));
    CHECK(Child.GetComponent<FTransformComponent>().Local.Scale == Scale);
}
