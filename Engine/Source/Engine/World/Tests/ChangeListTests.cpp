#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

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
class LChangeListTestLibrary final
{
public: // Functions
    LChangeListTestLibrary() = delete;

    /** The names of Entities, in order, so a failing check shows them */
    [[nodiscard]] static TArray<FString> NamesOf(const TArray<FEntity>& Entities)
    {
        TArray<FString> Names;
        for (const FEntity Entity : Entities)
        {
            Names.Add(Entity.IsValid() ? FString(Entity.GetName()) : FString("(gone)"));
        }
        return Names;
    }
};

// Moves an entity before the physics, as gameplay does
class SChangeTestMoverSubsystem final : public SSubsystem
{
public: // Functions
    /** Moves Target 10 along X */
    void OnFixedUpdate([[maybe_unused]] MWorld& World, [[maybe_unused]] float FixedDeltaTime) override
    {
        Target.EditComponent<CTransformComponent>().Local.Location.X += 10.0f;
    }

public: // Variables
    /** The entity moved each step */
    FEntity Target;
};

// Reads where an entity is in the world, in the physics' place in the step
class SChangeTestReaderSubsystem final : public SSubsystem
{
public: // Functions
    /** Keeps where Target is in the world now */
    void OnFixedUpdate([[maybe_unused]] MWorld& World, [[maybe_unused]] float FixedDeltaTime) override
    {
        Seen = Target.GetComponent<CTransformComponent>().World.Location;
    }

public: // Variables
    /** The entity read each step */
    FEntity Target;

    /** Where Target was in the world when it was read */
    FVector Seen;
};

TEST_CASE("The physics sees the world transforms of what gameplay moved before it, and blending still starts where the step began")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<CTransformComponent>();
    const FEntity Child = World->CreateEntity("Child");
    Child.AddComponent<CTransformComponent>().Local.Location = FVector(0.0f, 5.0f, 0.0f);
    Child.SetParent(Parent);
    World->AddSubsystem<SChangeTestMoverSubsystem>(ETickGroup::PrePhysics).Target = Parent;
    SChangeTestReaderSubsystem& Reader = World->AddSubsystem<SChangeTestReaderSubsystem>(ETickGroup::Physics);
    Reader.Target = Child;

    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Reader.Seen == FVector(10.0f, 5.0f, 0.0f));
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Reader.Seen == FVector(20.0f, 5.0f, 0.0f));
    CHECK(Child.GetComponent<CTransformComponent>().PreviousWorld.Location == FVector(10.0f, 5.0f, 0.0f));
    CHECK(Child.GetComponent<CTransformComponent>().World.Location == FVector(20.0f, 5.0f, 0.0f));
}

TEST_CASE("A change list starts with what has the components, then holds only what changed since it was taken")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity First = World->CreateEntity("First");
    First.AddComponent<FChangeTestA>();
    const FEntity Second = World->CreateEntity("Second");
    Second.AddComponent<FChangeTestA>();
    World->CreateEntity("Other").AddComponent<FChangeTestB>();

    const int32 List = World->WatchChanges<FChangeTestA>();
    CHECK(LChangeListTestLibrary::NamesOf(World->TakeChanges(List)) == TArray<FString>{"First", "Second"});
    CHECK(World->TakeChanges(List).IsEmpty());

    // Reading is no change; editing is, once however often
    CHECK(Second.GetComponent<FChangeTestA>().Value == 0);
    CHECK(Second.FindComponent<FChangeTestA>() != nullptr);
    World->Each<FChangeTestA>([](FEntity, const FChangeTestA&)
    {
    });
    CHECK(World->TakeChanges(List).IsEmpty());
    Second.EditComponent<FChangeTestA>().Value = 1;
    Second.EditComponent<FChangeTestA>().Value = 2;
    First.FindOrAddComponent<FChangeTestA>().Value = 3;
    CHECK(LChangeListTestLibrary::NamesOf(World->TakeChanges(List)) == TArray<FString>{"Second", "First"});
}

TEST_CASE("A change list hears adds, removes and destruction, and never of the types it does not watch")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const int32 List = World->WatchChanges<FChangeTestA>();
    const FEntity Added = World->CreateEntity("Added");
    Added.AddComponent<FChangeTestA>();
    const FEntity Removed = World->CreateEntity("Removed");
    Removed.AddComponent<FChangeTestA>();
    const FEntity Destroyed = World->CreateEntity("Destroyed");
    Destroyed.AddComponent<FChangeTestA>();
    const FEntity Other = World->CreateEntity("Other");
    Other.AddComponent<FChangeTestB>();
    (void)World->TakeChanges(List);

    Other.EditComponent<FChangeTestB>().Value = 5;
    Other.MarkChanged();
    CHECK(World->TakeChanges(List).IsEmpty());

    Removed.RemoveComponent<FChangeTestA>();
    Destroyed.Destroy();
    Added.EditComponent<FChangeTestA>().Value = 1;
    const TArray<FEntity> Changes = World->TakeChanges(List);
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
    const FEntity Old = World->CreateEntity("Old");
    Old.AddComponent<FChangeTestA>();
    Old.Destroy();
    const FEntity New = World->CreateEntity("New");
    New.AddComponent<FChangeTestA>();
    REQUIRE(New.GetNumber() != Old.GetNumber());

    const TArray<FEntity> Changes = World->TakeChanges(List);
    REQUIRE(Changes.Num() == 2);
    CHECK(Changes[0] == Old);
    CHECK_FALSE(Changes[0].IsValid());
    CHECK(Changes[1] == New);
}

TEST_CASE("Switching an entity off, moving it under another and marking it list it and everything under it")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<FChangeTestA>();
    const FEntity Child = World->CreateEntity("Child");
    Child.AddComponent<FChangeTestA>();
    Child.SetParent(Parent);
    const FEntity Grandchild = World->CreateEntity("Grandchild");
    Grandchild.AddComponent<FChangeTestA>();
    Grandchild.SetParent(Child);
    const FEntity Elsewhere = World->CreateEntity("Elsewhere");
    Elsewhere.AddComponent<FChangeTestA>();
    const int32 List = World->WatchChanges<FChangeTestA>();
    (void)World->TakeChanges(List);

    Parent.SetActive(false);
    CHECK(LChangeListTestLibrary::NamesOf(World->TakeChanges(List)) == TArray<FString>{"Parent", "Child", "Grandchild"});
    Parent.SetActive(false);
    CHECK(World->TakeChanges(List).IsEmpty());

    Child.SetParent(Elsewhere);
    CHECK(LChangeListTestLibrary::NamesOf(World->TakeChanges(List)) == TArray<FString>{"Child", "Grandchild"});

    Elsewhere.MarkChanged();
    CHECK(LChangeListTestLibrary::NamesOf(World->TakeChanges(List)) == TArray<FString>{"Elsewhere"});
}

TEST_CASE("Two change lists of the same type each hear every change")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Entity = World->CreateEntity("Entity");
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
    const FEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<CTransformComponent>();
    const FEntity Child = World->CreateEntity("Child");
    Child.AddComponent<CTransformComponent>().Local.Location = FVector(10.0f, 0.0f, 0.0f);
    Child.SetParent(Parent);
    World->RefreshTransforms();
    const int32 List = World->WatchChanges<CTransformComponent>();
    (void)World->TakeChanges(List);

    Parent.EditComponent<CTransformComponent>().Local.Location = FVector(0.0f, 5.0f, 0.0f);
    World->RefreshTransforms();
    CHECK(Child.GetComponent<CTransformComponent>().World.Location == FVector(10.0f, 5.0f, 0.0f));
    CHECK(LChangeListTestLibrary::NamesOf(World->TakeChanges(List)) == TArray<FString>{"Parent", "Child"});
    World->RefreshTransforms();
    CHECK(World->TakeChanges(List).IsEmpty());
}

TEST_CASE("Moving one entity in a thousand recomputes and lists only it and what is under it")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    TArray<FEntity> Roots;
    for (int32 Index = 0; Index < 1000; ++Index)
    {
        const FEntity Root = World->CreateEntity(FString::Format("Root {}", Index));
        Root.AddComponent<CTransformComponent>().Local.Location = FVector(static_cast<float>(Index), 0.0f, 0.0f);
        Roots.Add(Root);
    }
    const FEntity Child = World->CreateEntity("Child");
    Child.AddComponent<CTransformComponent>().Local.Location = FVector(0.0f, 10.0f, 0.0f);
    Child.SetParent(Roots[500]);
    World->RefreshTransforms();
    const int32 List = World->WatchChanges<CTransformComponent>();
    (void)World->TakeChanges(List);

    Roots[500].EditComponent<CTransformComponent>().Local.Location.Z = 7.0f;
    World->RefreshTransforms();
    CHECK(LChangeListTestLibrary::NamesOf(World->TakeChanges(List)) == TArray<FString>{"Root 500", "Child"});
    CHECK(Child.GetComponent<CTransformComponent>().World.Location == FVector(500.0f, 10.0f, 7.0f));
    CHECK(Roots[499].GetComponent<CTransformComponent>().World.Location == FVector(499.0f, 0.0f, 0.0f));
    CHECK(!World->FindStaleTransform().IsValid());
}

TEST_CASE("A child listed before its parent still ends at its parent's new place")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<CTransformComponent>();
    const FEntity Child = World->CreateEntity("Child");
    Child.AddComponent<CTransformComponent>();
    Child.SetParent(Parent);
    World->RefreshTransforms();

    Child.EditComponent<CTransformComponent>().Local.Location = FVector(1.0f, 0.0f, 0.0f);
    Parent.EditComponent<CTransformComponent>().Local.Location = FVector(0.0f, 2.0f, 0.0f);
    World->RefreshTransforms();
    CHECK(Child.GetComponent<CTransformComponent>().World.Location == FVector(1.0f, 2.0f, 0.0f));

    // Detached, it hangs from nothing again
    Child.SetParent(FEntity());
    World->RefreshTransforms();
    CHECK(Child.GetComponent<CTransformComponent>().World.Location == FVector(1.0f, 0.0f, 0.0f));
    CHECK(!World->FindStaleTransform().IsValid());
}

TEST_CASE("Only what moved starts its blending again at the next step, and a still entity keeps blending from where it is")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Mover = World->CreateEntity("Mover");
    Mover.AddComponent<CTransformComponent>();
    const FEntity Still = World->CreateEntity("Still");
    Still.AddComponent<CTransformComponent>().Local.Location = FVector(5.0f, 0.0f, 0.0f);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Still.GetComponent<CTransformComponent>().PreviousWorld.Location == FVector(5.0f, 0.0f, 0.0f));

    Mover.EditComponent<CTransformComponent>().Local.Location = FVector(10.0f, 0.0f, 0.0f);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Mover.GetComponent<CTransformComponent>().PreviousWorld.Location == FVector(0.0f, 0.0f, 0.0f));
    CHECK(Mover.GetComponent<CTransformComponent>().World.Location == FVector(10.0f, 0.0f, 0.0f));

    // A step in which it stays put settles it, and so do later ones
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Mover.GetComponent<CTransformComponent>().PreviousWorld.Location == FVector(10.0f, 0.0f, 0.0f));
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Mover.GetComponent<CTransformComponent>().PreviousWorld.Location == FVector(10.0f, 0.0f, 0.0f));
    CHECK(Still.GetComponent<CTransformComponent>().PreviousWorld.Location == FVector(5.0f, 0.0f, 0.0f));
}

TEST_CASE("Moving the origin lists nothing and keeps every world transform equal to its local one")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<CTransformComponent>().Local.Location = FVector(1000.0f, 0.0f, 0.0f);
    const FEntity Child = World->CreateEntity("Child");
    Child.AddComponent<CTransformComponent>().Local.Location = FVector(10.0f, 0.0f, 0.0f);
    Child.SetParent(Parent);
    World->RefreshTransforms();
    const int32 List = World->WatchChanges<CTransformComponent>();
    (void)World->TakeChanges(List);

    World->ShiftOrigin(FVector(1000.0f, 0.0f, 0.0f));
    CHECK(World->TakeChanges(List).IsEmpty());
    CHECK(Parent.GetComponent<CTransformComponent>().World.Location == FVector(0.0f, 0.0f, 0.0f));
    CHECK(Child.GetComponent<CTransformComponent>().World.Location == FVector(10.0f, 0.0f, 0.0f));
    CHECK(Child.GetComponent<CTransformComponent>().PreviousWorld.Location == FVector(10.0f, 0.0f, 0.0f));
    CHECK(!World->FindStaleTransform().IsValid());
    World->RefreshTransforms();
    CHECK(World->TakeChanges(List).IsEmpty());
}

TEST_CASE("A transform written without Edit is found stale, and marking it brings it up to date")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Entity = World->CreateEntity("Entity");
    Entity.AddComponent<CTransformComponent>();
    World->RefreshTransforms();

    const_cast<CTransformComponent&>(Entity.GetComponent<CTransformComponent>()).Local.Location = FVector(3.0f, 0.0f, 0.0f);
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
    const FEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<CTransformComponent>().Local.Location = FVector(0.0f, 4.0f, 0.0f);
    const FEntity Child = World->CreateEntity("Child");
    Child.AddComponent<CTransformComponent>().Local.Location = FVector(1.0f, 0.0f, 0.0f);
    Child.SetParent(Parent);
    World->RefreshTransforms();
    CHECK(Child.GetComponent<CTransformComponent>().World.Location == FVector(1.0f, 4.0f, 0.0f));

    Parent.RemoveComponent<CTransformComponent>();
    World->RefreshTransforms();
    CHECK(Child.GetComponent<CTransformComponent>().World.Location == FVector(1.0f, 0.0f, 0.0f));

    Parent.AddComponent<CTransformComponent>().Local.Location = FVector(0.0f, 6.0f, 0.0f);
    World->RefreshTransforms();
    CHECK(Child.GetComponent<CTransformComponent>().World.Location == FVector(1.0f, 6.0f, 0.0f));
    CHECK(!World->FindStaleTransform().IsValid());
}

TEST_CASE("An entity that moves over several frames between steps restarts its blending once, at the next step")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Mover = World->CreateEntity("Mover");
    Mover.AddComponent<CTransformComponent>();
    World->FixedUpdate(1.0f / 60.0f);

    for (int32 Frame = 1; Frame <= 3; ++Frame)
    {
        Mover.EditComponent<CTransformComponent>().Local.Location = FVector(static_cast<float>(Frame), 0.0f, 0.0f);
        World->Update(1.0f / 180.0f);
        CHECK(Mover.GetComponent<CTransformComponent>().PreviousWorld.Location == FVector(0.0f, 0.0f, 0.0f));
    }
    CHECK(Mover.GetComponent<CTransformComponent>().bMoved);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Mover.GetComponent<CTransformComponent>().PreviousWorld.Location == FVector(3.0f, 0.0f, 0.0f));
    CHECK(!Mover.GetComponent<CTransformComponent>().bMoved);
}

TEST_CASE("A step marks as moved what moved in it, children of a moved parent too, and nothing that stayed still")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Parent = World->CreateEntity("Parent");
    const FEntity Child = World->CreateEntity("Child");
    const FEntity Still = World->CreateEntity("Still");
    Parent.AddComponent<CTransformComponent>();
    Child.AddComponent<CTransformComponent>().Local.Location = FVector(1.0f, 0.0f, 0.0f);
    Still.AddComponent<CTransformComponent>();
    Child.SetParent(Parent);
    World->FixedUpdate(1.0f / 60.0f);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(!Parent.GetComponent<CTransformComponent>().bMoved);
    CHECK(!Child.GetComponent<CTransformComponent>().bMoved);

    Parent.EditComponent<CTransformComponent>().Local.Location = FVector(0.0f, 2.0f, 0.0f);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Parent.GetComponent<CTransformComponent>().bMoved);
    CHECK(Child.GetComponent<CTransformComponent>().bMoved);
    CHECK(!Still.GetComponent<CTransformComponent>().bMoved);

    World->FixedUpdate(1.0f / 60.0f);
    CHECK(!Parent.GetComponent<CTransformComponent>().bMoved);
    CHECK(!Child.GetComponent<CTransformComponent>().bMoved);
}

TEST_CASE("An edit world counts as moved only what moved since its last update, tools' refreshes included")
{
    TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldType::Edit);
    const FEntity Mover = World->CreateEntity("Mover");
    Mover.AddComponent<CTransformComponent>();
    World->EditUpdate(1.0f / 60.0f);
    World->EditUpdate(1.0f / 60.0f);
    CHECK(!Mover.GetComponent<CTransformComponent>().bMoved);

    Mover.EditComponent<CTransformComponent>().Local.Location = FVector(4.0f, 0.0f, 0.0f);
    World->EditUpdate(1.0f / 60.0f);
    CHECK(Mover.GetComponent<CTransformComponent>().bMoved);
    CHECK(Mover.GetComponent<CTransformComponent>().PreviousWorld.Location == FVector(0.0f, 0.0f, 0.0f));

    World->EditUpdate(1.0f / 60.0f);
    CHECK(!Mover.GetComponent<CTransformComponent>().bMoved);
    CHECK(Mover.GetComponent<CTransformComponent>().PreviousWorld.Location == FVector(4.0f, 0.0f, 0.0f));

    // A tool that moves it and refreshes at once still shows it moved until the next update
    Mover.EditComponent<CTransformComponent>().Local.Location = FVector(5.0f, 0.0f, 0.0f);
    World->RefreshTransforms();
    CHECK(Mover.GetComponent<CTransformComponent>().bMoved);
    World->EditUpdate(1.0f / 60.0f);
    CHECK(!Mover.GetComponent<CTransformComponent>().bMoved);
}

// Moves its entity by Stride in each step, after everything else, as a camera does
class BLateTestMoverBehavior final : public BBehavior
{
public: // Functions
    /** Constructor */
    BLateTestMoverBehavior() { SetTickGroup(ETickGroup::Late); }

    void OnFixedUpdate(float) override { GetEntity().EditComponent<CTransformComponent>().Local.Location.X += Stride; }
    void OnUpdate(float) override { GetEntity().EditComponent<CTransformComponent>().Local.Location.Y += FrameStride; }

public: // Variables
    /** How far it goes in a fixed step, in centimeters */
    float Stride = 0.0f;

    /** How far it goes in a frame, in centimeters */
    float FrameStride = 0.0f;
};

TEST_CASE("What moves late in a step blends over that step, and shows in the frame it moved in")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Camera = World->CreateEntity("Camera");
    Camera.AddComponent<CTransformComponent>();
    BLateTestMoverBehavior& Mover = Camera.AddBehavior<BLateTestMoverBehavior>();
    World->FixedUpdate(1.0f / 60.0f);

    // Two steps in one frame: the picture is between the first and the second
    Mover.Stride = 10.0f;
    World->FixedUpdate(1.0f / 60.0f);
    World->FixedUpdate(1.0f / 60.0f);
    const CTransformComponent& Transform = Camera.GetComponent<CTransformComponent>();
    CHECK(Transform.PreviousWorld.Location.X == doctest::Approx(10.0f));
    CHECK(Transform.World.Location.X == doctest::Approx(20.0f));

    Mover.FrameStride = 5.0f;
    World->Update(1.0f / 60.0f, 0.5f);
    CHECK(Camera.GetComponent<CTransformComponent>().World.Location.Y == doctest::Approx(5.0f));
    CHECK(Camera.ComputeDrawnTransform().Location.X == doctest::Approx(15.0f));
}

TEST_CASE("A world place put under a turned and scaled parent comes back the same, and leaves the scale alone")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Parent = World->CreateEntity("Parent");
    FTransform Turned;
    Turned.Location = FVector(100.0f, 20.0f, -5.0f);
    Turned.Rotation = FRotator(10.0f, 70.0f, 0.0f).ToQuat();
    Turned.Scale = FVector(1.1f, 1.1f, 1.1f);
    Parent.AddComponent<CTransformComponent>().Local = Turned;
    const FEntity Child = World->CreateEntity("Child");
    const FVector Scale = FVector(0.7f, 1.3f, 2.1f);
    Child.AddComponent<CTransformComponent>().Local.Scale = Scale;
    REQUIRE(Child.SetParent(Parent));

    const FQuat Rotation = FRotator(0.0f, -30.0f, 0.0f).ToQuat();
    for (int32 Step = 0; Step < 600; ++Step)
    {
        Child.SetWorldPlace(FVector(static_cast<float>(Step), 50.0f, 7.0f), Rotation);
        World->FixedUpdate(1.0f / 60.0f);
    }
    CHECK(Child.GetComponent<CTransformComponent>().World.Location.Equals(FVector(599.0f, 50.0f, 7.0f), 0.01f));
    CHECK(Child.GetComponent<CTransformComponent>().World.Rotation.Equals(Rotation, 0.001f));
    CHECK(Child.GetComponent<CTransformComponent>().Local.Scale == Scale);
}
