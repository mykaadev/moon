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

TEST_CASE("A change list starts with what has the components, then holds only what changed since it was taken")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity First = World->CreateEntity("First");
    First.Add<FChangeTestA>();
    const MEntity Second = World->CreateEntity("Second");
    Second.Add<FChangeTestA>();
    World->CreateEntity("Other").Add<FChangeTestB>();

    const int32 List = World->WatchChanges<FChangeTestA>();
    CHECK(FChangeListTest::NamesOf(World->TakeChanges(List)) == TArray<FString>{"First", "Second"});
    CHECK(World->TakeChanges(List).IsEmpty());

    // Reading is no change; editing is, once however often
    CHECK(Second.Get<FChangeTestA>().Value == 0);
    CHECK(Second.Find<FChangeTestA>() != nullptr);
    World->Each<FChangeTestA>([](MEntity, const FChangeTestA&) {});
    CHECK(World->TakeChanges(List).IsEmpty());
    Second.Edit<FChangeTestA>().Value = 1;
    Second.Edit<FChangeTestA>().Value = 2;
    First.FindOrAdd<FChangeTestA>().Value = 3;
    CHECK(FChangeListTest::NamesOf(World->TakeChanges(List)) == TArray<FString>{"Second", "First"});
}

TEST_CASE("A change list hears adds, removes and destruction, and never of the types it does not watch")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const int32 List = World->WatchChanges<FChangeTestA>();
    const MEntity Added = World->CreateEntity("Added");
    Added.Add<FChangeTestA>();
    const MEntity Removed = World->CreateEntity("Removed");
    Removed.Add<FChangeTestA>();
    const MEntity Destroyed = World->CreateEntity("Destroyed");
    Destroyed.Add<FChangeTestA>();
    const MEntity Other = World->CreateEntity("Other");
    Other.Add<FChangeTestB>();
    (void)World->TakeChanges(List);

    Other.Edit<FChangeTestB>().Value = 5;
    Other.MarkChanged();
    CHECK(World->TakeChanges(List).IsEmpty());

    Removed.Remove<FChangeTestA>();
    Destroyed.Destroy();
    Added.Edit<FChangeTestA>().Value = 1;
    const TArray<MEntity> Changes = World->TakeChanges(List);
    REQUIRE(Changes.Num() == 3);
    CHECK(Changes[0] == Removed);
    CHECK_FALSE(Changes[0].Has<FChangeTestA>());
    CHECK_FALSE(Changes[1].IsValid());
    CHECK(Changes[2] == Added);
}

TEST_CASE("A destroyed entity and the new one that takes its number are both listed")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const int32 List = World->WatchChanges<FChangeTestA>();
    const MEntity Old = World->CreateEntity("Old");
    Old.Add<FChangeTestA>();
    Old.Destroy();
    const MEntity New = World->CreateEntity("New");
    New.Add<FChangeTestA>();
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
    Parent.Add<FChangeTestA>();
    const MEntity Child = World->CreateEntity("Child");
    Child.Add<FChangeTestA>();
    Child.SetParent(Parent);
    const MEntity Grandchild = World->CreateEntity("Grandchild");
    Grandchild.Add<FChangeTestA>();
    Grandchild.SetParent(Child);
    const MEntity Elsewhere = World->CreateEntity("Elsewhere");
    Elsewhere.Add<FChangeTestA>();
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
    Entity.Add<FChangeTestA>();
    const int32 Second = World->WatchChanges<FChangeTestA, FChangeTestB>();
    CHECK(World->TakeChanges(First).Num() == 1);
    CHECK(World->TakeChanges(Second).Num() == 1);
    Entity.Add<FChangeTestB>();
    CHECK(World->TakeChanges(First).IsEmpty());
    CHECK(World->TakeChanges(Second).Num() == 1);
}

TEST_CASE("A world transform that the transform pass moves lists its transform")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Parent = World->CreateEntity("Parent");
    Parent.Add<FTransformComponent>();
    const MEntity Child = World->CreateEntity("Child");
    Child.Add<FTransformComponent>().Local.Location = {10.0f, 0.0f, 0.0f};
    Child.SetParent(Parent);
    World->RefreshTransforms();
    const int32 List = World->WatchChanges<FTransformComponent>();
    (void)World->TakeChanges(List);

    Parent.Edit<FTransformComponent>().Local.Location = {0.0f, 5.0f, 0.0f};
    World->UpdateWorldTransforms();
    CHECK(Child.Get<FTransformComponent>().World.Location == FVector{10.0f, 5.0f, 0.0f});
    CHECK(FChangeListTest::NamesOf(World->TakeChanges(List)) == TArray<FString>{"Parent", "Child"});
    World->UpdateWorldTransforms();
    CHECK(World->TakeChanges(List).IsEmpty());
}
