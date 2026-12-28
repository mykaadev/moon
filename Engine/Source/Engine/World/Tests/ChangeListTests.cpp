#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Types/TEntityFollower.h"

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

TEST_CASE("TEntityMap holds the same as a TMap, also while a new entity has the place of one that is gone")
{
    // The low bits are the place, the high ones how often it was used again
    FRandomStream Random(7);
    TEntityMap<int32> Fast;
    TMap<uint32, int32> Map;
    bool bSame = true;
    for (int32 Turn = 0; Turn < 20000; ++Turn)
    {
        const uint32 Number = static_cast<uint32>(Random.IntInRange(0, 2)) << 20 | static_cast<uint32>(Random.IntInRange(0, 200));
        if (Random.IntInRange(0, 1) == 0)
        {
            bSame = bSame && Fast.Remove(Number) == Map.Remove(Number);
        }
        else
        {
            Fast.Add(Number, Turn);
            Map.Add(Number, Turn);
        }
        const int32* const Found = Fast.Find(Number);
        bSame = bSame && (Found != nullptr ? *Found == Map.FindRef(Number) : !Map.Contains(Number));
    }
    for (const auto& [Number, Value] : Map)
    {
        bSame = bSame && Fast.Contains(Number) && *Fast.Find(Number) == Value;
    }
    CHECK(bSame);
    CHECK(Fast.Num() == Map.Num());
}

// What a follower keeps for an entity in the test
struct FChangeTestRecord final
{
    /** Its entity */
    FEntity Entity;

    /** How often it changed, the first time included */
    int32 Changes = 0;
};

TEST_CASE("A follower keeps one record for each active entity with the component, and looks only at what changed")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const auto Make = [&World](FStringView Name)
    {
        const FEntity Entity = World->CreateEntity(Name);
        Entity.AddComponent<CTransformComponent>();
        Entity.AddComponent<FChangeTestA>();
        return Entity;
    };
    const FEntity First = Make("First");
    const FEntity Second = Make("Second");
    const FEntity Third = Make("Third");
    TEntityFollower<FChangeTestRecord, FChangeTestA, FChangeTestB> Follower;
    int32 Left = 0;
    const auto Follow = [&World, &Follower, &Left]()
    {
        return Follower.Follow(*World, [&Left](const FChangeTestRecord&) { ++Left; }, [](FChangeTestRecord& Record) { ++Record.Changes; });
    };
    CHECK(Follow());
    CHECK(Follower.GetRecords().Num() == 3);
    CHECK_FALSE(Follow());

    // An edit reaches its record alone, also through the other type
    const FChangeTestRecord* const Kept = Follower.Find(Third);
    Third.EditComponent<FChangeTestA>().Value = 1;
    CHECK(Follow());
    Third.AddComponent<FChangeTestB>();
    CHECK(Follow());
    CHECK(Kept->Changes == 3);
    CHECK(Follower.Find(Second)->Changes == 1);

    // Off, without the component or destroyed: gone, and the others keep their records
    First.SetActive(false);
    Second.RemoveComponent<FChangeTestA>();
    CHECK(Follow());
    CHECK(Left == 2);
    CHECK(Follower.Find(First) == nullptr);
    CHECK(Follower.Find(Third) == Kept);
    First.SetActive(true);
    Third.Destroy();
    CHECK(Follow());
    CHECK(Left == 3);
    REQUIRE(Follower.GetRecords().Num() == 1);
    CHECK(Follower.Find(First)->Changes == 1);
}
