#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Types/TBehaviorEvent.h"
#include "WorldTestTypes.h"

#include <doctest/doctest.h>

TEST_CASE("Entities hold components, are found by name, and their handles turn invalid when destroyed")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Rock = World->CreateEntity("Rock");
    CHECK(Rock.IsValid());
    CHECK(Rock.GetName() == "Rock");
    Rock.AddComponent<CCounterComponent>().Count = 4;
    CHECK(Rock.GetComponent<CCounterComponent>().Count == 4);
    CHECK(Rock.HasComponent<CCounterComponent>());
    CHECK(Rock.FindComponent<CTransformComponent>() == nullptr);
    CHECK(World->FindEntity("Rock") == Rock);
    CHECK_FALSE(World->FindEntity("Ship").IsValid());

    Rock.RemoveComponent<CCounterComponent>();
    CHECK_FALSE(Rock.HasComponent<CCounterComponent>());

    Rock.Destroy();
    CHECK_FALSE(Rock.IsValid());
    CHECK(World->GetEntityCount() == 0);

    // A new entity may reuse the storage, but never answers to the old handle
    const FEntity Next = World->CreateEntity("Next");
    CHECK(Next.IsValid());
    CHECK_FALSE(Rock.IsValid());
    CHECK(Next != Rock);
}

TEST_CASE("Behaviors sit on entities, start once, and run in each tick group in the order they were added")
{
    TArray<FString> Log;
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Door = World->CreateEntity("Door");
    Door.AddComponent<CCounterComponent>();
    const FEntity Lamp = World->CreateEntity("Lamp");
    Door.AddBehavior<BCountBehavior>(Log, "late", ETickGroup::Late);
    Lamp.AddBehavior<BCountBehavior>(Log, "pre", ETickGroup::PrePhysics);
    Door.AddBehavior<BCountBehavior>(Log, "post", ETickGroup::PostPhysics);
    Door.AddBehavior<BCountBehavior>(Log, "pre2", ETickGroup::PrePhysics);
    CHECK(Log.IsEmpty());
    CHECK(Door.GetBehaviors().Num() == 3);

    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Log == TArray<FString>{"late start", "pre start", "post start", "pre2 start", "pre", "pre2", "post", "late"});
    CHECK(Door.GetComponent<CCounterComponent>().Count == 3);

    Log.SetNum(0);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Log == TArray<FString>{"pre", "pre2", "post", "late"});

    // An entity stops with a parent that is made inactive, two above it too, and goes on once it has another
    const FEntity House = World->CreateEntity("House");
    const FEntity Room = World->CreateEntity("Room");
    REQUIRE(Room.SetParent(House));
    REQUIRE(Door.SetParent(Room));
    const auto Step = [&World, &Log]()
    {
        Log.SetNum(0);
        World->FixedUpdate(1.0f / 60.0f);
        return Log.Num();
    };
    CHECK(Step() == 4);
    House.SetActive(false);
    CHECK(Step() == 1);
    REQUIRE(Door.SetParent(FEntity()));
    CHECK(Step() == 4);
    REQUIRE(Door.SetParent(Room));
    CHECK(Step() == 1);
    House.SetActive(true);
    CHECK(Step() == 4);
}

TEST_CASE("A behavior goes with its entity or when removed, running OnDestroy, and a step finishes before it is let go")
{
    TArray<FString> Log;
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Rock = World->CreateEntity("Rock");
    BCountBehavior& First = Rock.AddBehavior<BCountBehavior>(Log, "first");
    Rock.AddBehavior<BCountBehavior>(Log, "second");
    World->FixedUpdate(1.0f / 60.0f);
    Log.SetNum(0);

    // Removed outside a step: at once
    Rock.RemoveBehavior(First);
    CHECK(Log == TArray<FString>{"first gone"});
    CHECK(Rock.GetBehaviors().Num() == 1);

    // Its entity destroyed: OnDestroy runs, and nothing of it runs again
    Log.SetNum(0);
    Rock.Destroy();
    CHECK(Log == TArray<FString>{"second gone"});
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Log == TArray<FString>{"second gone"});

    // A behavior that never started never gets OnDestroy
    const FEntity Star = World->CreateEntity("Star");
    BCountBehavior& Unstarted = Star.AddBehavior<BCountBehavior>(Log, "star");
    Log.SetNum(0);
    Star.RemoveBehavior(Unstarted);
    CHECK(Log.IsEmpty());

    // The world ending ends the behaviors still there
    const FEntity Moon = World->CreateEntity("Moon");
    Moon.AddBehavior<BCountBehavior>(Log, "moon");
    World->FixedUpdate(1.0f / 60.0f);
    Log.SetNum(0);
    World.Reset();
    CHECK(Log == TArray<FString>{"moon gone"});
}

// A subsystem that keeps a score, and counts the steps it ran
class SScoreKeeperSubsystem final : public SSubsystem
{
public: // Functions
    void OnStart(MWorld&) override { ++Starts; }
    void OnFixedUpdate(MWorld&, float) override { ++Steps; }

public: // Variables
    int32 Score = 0;
    int32 Starts = 0;
    int32 Steps = 0;
};

TEST_CASE("Subsystems are found by type; a session subsystem outlives its world and runs before the world's own")
{
    MSession Session;
    SScoreKeeperSubsystem& Scores = Session.AddSubsystem<SScoreKeeperSubsystem>(ETickGroup::PrePhysics);
    TArray<FString> Log;
    {
        TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldType::Game, &Session);
        World->CreateEntity("Counter").AddBehavior<BCountBehavior>(Log, "count");
        CHECK(World->FindSubsystem<SScoreKeeperSubsystem>() == &Scores);
        World->FindSubsystem<SScoreKeeperSubsystem>()->Score = 7;
        World->FixedUpdate(1.0f / 60.0f);
        World->FixedUpdate(1.0f / 60.0f);
    }
    CHECK(Scores.Starts == 1);
    CHECK(Scores.Steps == 2);

    // A new world, as when Play starts again: the session's subsystem kept its state
    TUniquePtr<MWorld> Next = MWorld::Create(nullptr, EWorldType::Game, &Session);
    CHECK(Next->FindSubsystem<SScoreKeeperSubsystem>()->Score == 7);

    // It starts once in this world too, before its first step here
    Next->FixedUpdate(1.0f / 60.0f);
    Next->FixedUpdate(1.0f / 60.0f);
    CHECK(Scores.Starts == 2);
    CHECK(Scores.Steps == 4);

    // A world subsystem of the same type goes first, and lives only as long as its world
    SScoreKeeperSubsystem& Own = Next->AddSubsystem<SScoreKeeperSubsystem>(ETickGroup::Late);
    CHECK(Next->FindSubsystem<SScoreKeeperSubsystem>() == &Own);
    CHECK(Session.FindSubsystem<SScoreKeeperSubsystem>() == &Scores);
    TUniquePtr<MWorld> Alone = MWorld::Create();
    CHECK(Alone->FindSubsystem<SScoreKeeperSubsystem>() == nullptr);
}

TEST_CASE("Destroying inside a step waits for its end, and takes the children along")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Ship = World->CreateEntity("Ship");
    const FEntity Flame = World->CreateEntity("Flame");
    REQUIRE(Flame.SetParent(Ship));
    Ship.AddComponent<CCounterComponent>();
    World->CreateEntity("Rock");

    // Destroying more than once, or a child too, is the same as once
    int32 SeenInLoop = 0;
    World->Each<CCounterComponent>([&SeenInLoop, Flame](FEntity Entity, const CCounterComponent&)
    {
        Entity.Destroy();
        Flame.Destroy();
        Entity.Destroy();
        SeenInLoop += Entity.IsValid() ? 1 : 0;
    });
    CHECK(SeenInLoop == 1);
    CHECK_FALSE(Ship.IsValid());
    CHECK_FALSE(Flame.IsValid());
    CHECK(World->GetEntityCount() == 1);
}

TEST_CASE("World transforms follow the parent, children are found by name, loops are refused, and the step before is kept")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Ship = World->CreateEntity("Ship");
    const FEntity Flame = World->CreateEntity("Flame");
    CTransformComponent ShipTransform;
    ShipTransform.Local.Location = FVector(100.0f, 0.0f, 0.0f);
    ShipTransform.Local.Rotation = FRotator(0.0f, 90.0f, 0.0f).ToQuat();
    Ship.AddComponent(ShipTransform);
    Flame.AddComponent<CTransformComponent>().Local.Location = FVector(-50.0f, 0.0f, 0.0f);
    REQUIRE(Flame.SetParent(Ship));
    CHECK_FALSE(Ship.SetParent(Flame));
    CHECK(Flame.GetParent() == Ship);
    CHECK(Ship.FindChild("Flame") == Flame);
    CHECK_FALSE(Ship.FindChild("Ship").IsValid());
    CHECK_FALSE(Flame.FindChild("Flame").IsValid());

    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Flame.GetComponent<CTransformComponent>().World.Location.Equals(FVector(100.0f, -50.0f, 0.0f)));
    CHECK(Flame.GetComponent<CTransformComponent>().PreviousWorld.Location.Equals(FVector(100.0f, -50.0f, 0.0f)));

    Ship.EditComponent<CTransformComponent>().Local.Location = FVector(200.0f, 0.0f, 0.0f);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Flame.GetComponent<CTransformComponent>().World.Location.Equals(FVector(200.0f, -50.0f, 0.0f)));
    CHECK(Flame.GetComponent<CTransformComponent>().PreviousWorld.Location.Equals(FVector(100.0f, -50.0f, 0.0f)));

    REQUIRE(Flame.SetParent(FEntity()));
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Flame.GetComponent<CTransformComponent>().World.Location.Equals(FVector(-50.0f, 0.0f, 0.0f)));

    // A teleport does not blend from the old place, nor do the entities under it
    REQUIRE(Flame.SetParent(Ship));
    World->FixedUpdate(1.0f / 60.0f);
    Ship.EditComponent<CTransformComponent>().Local.Location = FVector(5000.0f, 0.0f, 0.0f);
    Ship.EditComponent<CTransformComponent>().bTeleport = true;
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Ship.GetComponent<CTransformComponent>().PreviousWorld.Location.Equals(FVector(5000.0f, 0.0f, 0.0f)));
    CHECK(Flame.GetComponent<CTransformComponent>().PreviousWorld.Location.Equals(Flame.GetComponent<CTransformComponent>().World.Location));
    CHECK(Flame.GetComponent<CTransformComponent>().bLastMoveTeleported);

    // The next move blends again
    Ship.EditComponent<CTransformComponent>().Local.Location = FVector(5100.0f, 0.0f, 0.0f);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK_FALSE(Flame.GetComponent<CTransformComponent>().bLastMoveTeleported);
    CHECK(Ship.GetComponent<CTransformComponent>().PreviousWorld.Location.Equals(FVector(5000.0f, 0.0f, 0.0f)));
}

TEST_CASE("An event reaches behaviors that are on, and forgets the ones that are gone")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Rock = World->CreateEntity("Rock");
    TBehaviorEvent<int32> Event;
    BWorldTestListenerBehavior& First = Rock.AddBehavior<BWorldTestListenerBehavior>();
    BWorldTestListenerBehavior& Second = Rock.AddBehavior<BWorldTestListenerBehavior>();
    Event.Add(&First, &BWorldTestListenerBehavior::OnHeard);
    Event.Add(&Second, &BWorldTestListenerBehavior::OnHeard);

    Event.Broadcast(*World, 2);
    CHECK(First.Heard == 2);
    CHECK(Second.Heard == 2);

    // Switched off, it hears nothing; removed, its binding goes, and a new behavior does not get it
    Second.SetEnabled(false);
    Event.Broadcast(*World, 3);
    CHECK(First.Heard == 5);
    CHECK(Second.Heard == 2);
    Rock.RemoveBehavior(First);
    BWorldTestListenerBehavior& Third = Rock.AddBehavior<BWorldTestListenerBehavior>();
    Event.Broadcast(*World, 4);
    CHECK(Third.Heard == 0);
    Event.Remove(Second);
    CHECK(Event.IsEmpty());
}

// Keeps the last origin shift it heard of
class SOriginListenerSubsystem final : public SSubsystem
{
public:
    /** The last shift */
    FVector Heard;

    /** Keeps Offset */
    void OnOriginShifted(MWorld&, const FVector& Offset) override { Heard = Offset; }
};

TEST_CASE("Moving the origin moves every top entity the other way, keeps children with their parents, and tells subsystems")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    SOriginListenerSubsystem& Listener = World->AddSubsystem<SOriginListenerSubsystem>(ETickGroup::PrePhysics);
    FEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<CTransformComponent>().Local.Location = FVector(100000.0f, 0.0f, 0.0f);
    FEntity Child = World->CreateEntity("Child");
    Child.AddComponent<CTransformComponent>().Local.Location = FVector(10.0f, 0.0f, 0.0f);
    Child.SetParent(Parent);
    World->FixedUpdate(1.0f / 60.0f);

    World->ShiftOrigin(FVector(100000.0f, 0.0f, 0.0f));
    CHECK(World->GetOrigin() == FDoubleVector(100000.0, 0.0, 0.0));
    CHECK(Parent.GetComponent<CTransformComponent>().Local.Location.Equals(FVector::Zero()));
    CHECK(Child.GetComponent<CTransformComponent>().Local.Location.Equals(FVector(10.0f, 0.0f, 0.0f)));
    CHECK(Child.GetComponent<CTransformComponent>().World.Location.Equals(FVector(10.0f, 0.0f, 0.0f)));
    CHECK(Child.GetComponent<CTransformComponent>().PreviousWorld.Location.Equals(FVector(10.0f, 0.0f, 0.0f)));
    CHECK(Listener.Heard.Equals(FVector(100000.0f, 0.0f, 0.0f)));
    CHECK(World->ToUniverse(FVector::Zero()) == FDoubleVector(100000.0, 0.0, 0.0));
    CHECK(World->FromUniverse(FDoubleVector(100010.0, 0.0, 0.0)).Equals(FVector(10.0f, 0.0f, 0.0f)));
}

// A subsystem that writes its name into a log when it deinitializes
class SEndingTestSubsystem final : public SSubsystem
{
public: // Functions
    /** A subsystem that writes Name into Log */
    SEndingTestSubsystem(TArray<FString>& InLog, FStringView InName)
        : Log(InLog), Name(InName)
    {
    }

    void Deinitialize() override { Log.Add(Name); }

private: // Variables
    /** Where it writes */
    TArray<FString>& Log;

    /** Its name in the log */
    FString Name;
};

// A second type of it, so a world can hold both
class SOtherEndingTestSubsystem final : public SSubsystem
{
public: // Functions
    /** A subsystem that writes "Second" into Log */
    explicit SOtherEndingTestSubsystem(TArray<FString>& InLog)
        : Log(InLog)
    {
    }

    void Deinitialize() override { Log.Add("Second"); }

private: // Variables
    /** Where it writes */
    TArray<FString>& Log;
};
