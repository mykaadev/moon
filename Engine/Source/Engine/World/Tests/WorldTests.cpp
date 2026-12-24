#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Settings/MSettings.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"
#include "World/TBehaviorEvent.h"
#include "WorldTestTypes.h"

#include <doctest/doctest.h>

TEST_CASE("Entities hold components, are found by name, and their handles turn invalid when destroyed")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Rock = World->CreateEntity("Rock");
    CHECK(Rock.IsValid());
    CHECK(Rock.GetName() == "Rock");
    Rock.AddComponent<FCounterComponent>().Count = 4;
    CHECK(Rock.GetComponent<FCounterComponent>().Count == 4);
    CHECK(Rock.HasComponent<FCounterComponent>());
    CHECK(Rock.FindComponent<FTransformComponent>() == nullptr);
    CHECK(World->FindEntity("Rock") == Rock);
    CHECK_FALSE(World->FindEntity("Ship").IsValid());

    Rock.RemoveComponent<FCounterComponent>();
    CHECK_FALSE(Rock.HasComponent<FCounterComponent>());

    Rock.Destroy();
    CHECK_FALSE(Rock.IsValid());
    CHECK(World->GetEntityCount() == 0);

    // A new entity may reuse the storage, but never answers to the old handle
    const MEntity Next = World->CreateEntity("Next");
    CHECK(Next.IsValid());
    CHECK_FALSE(Rock.IsValid());
    CHECK(Next != Rock);
}

TEST_CASE("Tools list an entity's components by their type names")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Rock = World->CreateEntity("Rock");
    Rock.AddComponent<FTransformComponent>();
    Rock.AddComponent<FCounterComponent>();
    const MEntity Ship = World->CreateEntity("Ship");

    const TArray<FString> Names = World->GetComponentNames(Rock);
    REQUIRE(Names.Num() == 3);
    CHECK(Names[0] == "FCounterComponent");
    CHECK(Names[1] == "FNameComponent");
    CHECK(Names[2] == "FTransformComponent");
    CHECK(World->GetComponentNames(Ship).Num() == 1);

    Rock.Destroy();
    CHECK(World->GetComponentNames(Rock).IsEmpty());
}

TEST_CASE("The component registry finds, adds and removes reflected components by name")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    MComponentRegistry Registry;
    const FComponentType* const Sprite = Registry.FindComponentType("FSpriteComponent");
    REQUIRE(Sprite != nullptr);
    CHECK(Sprite->Struct->DisplayName == "Sprite");
    CHECK(Registry.FindComponentType("FCounterComponent") == nullptr);

    const MEntity Rock = World->CreateEntity("Rock");
    CHECK(Sprite->Find(Rock) == nullptr);
    Sprite->Add(Rock);
    REQUIRE(Sprite->Find(Rock) != nullptr);
    CHECK(Rock.GetComponent<FSpriteComponent>().Size == FVector2(100.0f, 100.0f));

    // A property writes through to the entity's component
    const FPropertyInfo* const DrawOrder = FReflection::FindProperty(*Sprite->Struct, "DrawOrder");
    REQUIRE(DrawOrder != nullptr);
    DrawOrder->GetValue<int32>(Sprite->Find(Rock)) = 4;
    CHECK(Rock.GetComponent<FSpriteComponent>().DrawOrder == 4);

    Sprite->Remove(Rock);
    CHECK_FALSE(Rock.HasComponent<FSpriteComponent>());

    // The name holds the entity's name, and the transform's location is a vector inside it
    const FComponentType* const Transform = Registry.FindComponentType("FTransformComponent");
    REQUIRE(Transform != nullptr);
    REQUIRE(Transform->Struct->Properties.Num() == 1);
    CHECK(Transform->Struct->Properties[0].Type == EPropertyType::Struct);
    CHECK(Transform->Struct->Properties[0].Struct->Properties[0].Type == EPropertyType::Vector);
    const int32 Count = Registry.GetTypes().Num();
    Registry.Register<FSpriteComponent>();
    CHECK(Registry.GetTypes().Num() == Count);
}

TEST_CASE("The behaviors that stay keep their order when others are destroyed, wherever those stand")
{
    // Destroys the entities named in Gone one by one, or together in one loop over the world, and gives the order of those that still run
    const auto RunWithout = [](const TArray<int32>& Gone, bool bTogether)
    {
        TArray<FString> Log;
        const TUniquePtr<MWorld> World = MWorld::Create();
        TArray<MEntity> Entities;
        for (int32 Index = 0; Index < 8; ++Index)
        {
            Entities.Add(World->CreateEntity(FString::Format("{}", Index)));
            Entities.Last().AddBehavior<MCount>(Log, FString::Format("{}", Index));
        }
        World->FixedUpdate(0.1f);
        if (bTogether)
        {
            // A loop over the world holds them back until it ends
            World->Each<FNameComponent>([&Entities, &Gone](MEntity Entity, const FNameComponent&)
            {
                if (Entity == Entities[0])
                {
                    for (const int32 Index : Gone)
                    {
                        Entities[Index].Destroy();
                    }
                }
            });
        }
        else
        {
            for (const int32 Index : Gone)
            {
                Entities[Index].Destroy();
            }
        }

        // One that comes after them runs last
        (void)World->CreateEntity("New").AddBehavior<MCount>(Log, "New");
        World->FixedUpdate(0.1f);
        Log.Clear();
        World->FixedUpdate(0.1f);
        return FString::Join(Log, " ");
    };
    for (const bool bTogether : {false, true})
    {
        CHECK(RunWithout({}, bTogether) == "0 1 2 3 4 5 6 7 New");
        CHECK(RunWithout({0}, bTogether) == "1 2 3 4 5 6 7 New");
        CHECK(RunWithout({7}, bTogether) == "0 1 2 3 4 5 6 New");
        CHECK(RunWithout({3}, bTogether) == "0 1 2 4 5 6 7 New");
        CHECK(RunWithout({6, 1, 4}, bTogether) == "0 2 3 5 7 New");
        CHECK(RunWithout({7, 0, 2, 3}, bTogether) == "1 4 5 6 New");
        CHECK(RunWithout({0, 1, 2, 3, 4, 5, 6, 7}, bTogether) == "New");
    }
}

TEST_CASE("Behaviors sit on entities, start once, and run in each tick group in the order they were added")
{
    TArray<FString> Log;
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Door = World->CreateEntity("Door");
    Door.AddComponent<FCounterComponent>();
    const MEntity Lamp = World->CreateEntity("Lamp");
    Door.AddBehavior<MCount>(Log, "late", ETickGroup::Late);
    Lamp.AddBehavior<MCount>(Log, "pre", ETickGroup::PrePhysics);
    Door.AddBehavior<MCount>(Log, "post", ETickGroup::PostPhysics);
    Door.AddBehavior<MCount>(Log, "pre2", ETickGroup::PrePhysics);
    CHECK(Log.IsEmpty());
    CHECK(Door.GetBehaviors().Num() == 3);

    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Log == TArray<FString>{"late start", "pre start", "post start", "pre2 start", "pre", "pre2", "post", "late"});
    CHECK(Door.GetComponent<FCounterComponent>().Count == 3);

    Log.SetNum(0);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Log == TArray<FString>{"pre", "pre2", "post", "late"});
}

TEST_CASE("A behavior finds the others on its entity by type or base, and stops while it or its entity is off")
{
    TArray<FString> Log;
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Ship = World->CreateEntity("Ship");
    MCount& Plain = Ship.AddBehavior<MCount>(Log, "plain");
    MSpecialCount& Special = Ship.AddBehavior<MSpecialCount>(Log, "special");
    CHECK(Ship.FindBehavior<MSpecialCount>() == &Special);
    CHECK(Ship.FindBehavior<MCount>() == &Plain);
    CHECK(Plain.FindBehavior<MSpecialCount>() == &Special);
    CHECK(Plain.GetEntity() == Ship);
    CHECK(&Plain.GetWorld() == World.Get());

    // Off: it neither starts nor runs, until it is on again
    Special.SetEnabled(false);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Log == TArray<FString>{"plain start", "plain"});
    Log.SetNum(0);
    Special.SetEnabled(true);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Log == TArray<FString>{"special start", "plain", "special"});

    // An inactive entity's behaviors wait
    Log.SetNum(0);
    Ship.SetActive(false);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Log.IsEmpty());
}

TEST_CASE("A behavior goes with its entity or when removed, running OnDestroy, and a step finishes before it is let go")
{
    TArray<FString> Log;
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Rock = World->CreateEntity("Rock");
    MCount& First = Rock.AddBehavior<MCount>(Log, "first");
    Rock.AddBehavior<MCount>(Log, "second");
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
    const MEntity Star = World->CreateEntity("Star");
    MCount& Unstarted = Star.AddBehavior<MCount>(Log, "star");
    Log.SetNum(0);
    Star.RemoveBehavior(Unstarted);
    CHECK(Log.IsEmpty());

    // The world ending ends the behaviors still there
    const MEntity Moon = World->CreateEntity("Moon");
    Moon.AddBehavior<MCount>(Log, "moon");
    World->FixedUpdate(1.0f / 60.0f);
    Log.SetNum(0);
    World.Reset();
    CHECK(Log == TArray<FString>{"moon gone"});
}

TEST_CASE("A behavior is set up, enabled and started in rounds, follows its switches, and is disabled before it is destroyed")
{
    TArray<FString> Log;
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Ship = World->CreateEntity("Ship");
    MLifecycle& Engine = Ship.AddBehavior<MLifecycle>(Log, "engine", true);
    MLifecycle& Shield = Ship.AddBehavior<MLifecycle>(Log, "shield");
    Shield.SetEnabled(false);

    // Every new behavior is set up before any is enabled, and enabled before any starts
    World->FixedUpdate(1.0f);
    CHECK(Log == TArray<FString>{"engine setup", "shield setup", "engine's partner setup", "engine enable", "engine's partner enable", "engine start", "engine's partner start", "engine step", "engine's partner step"});

    // Switched on, it is enabled and starts at the next step. The partner came last, so it runs last
    Log.SetNum(0);
    Shield.SetEnabled(true);
    Engine.SetEnabled(false);
    World->FixedUpdate(1.0f);
    CHECK(Log == TArray<FString>{"engine disable", "shield enable", "shield start", "shield step", "engine's partner step"});

    // Back on, it is enabled again but does not start again
    Log.SetNum(0);
    Engine.SetEnabled(true);
    World->FixedUpdate(1.0f);
    CHECK(Log == TArray<FString>{"engine enable", "engine step", "shield step", "engine's partner step"});
    Log.SetNum(0);
    Ship.SetActive(false);
    World->FixedUpdate(1.0f);
    CHECK(Log == TArray<FString>{"engine disable", "shield disable", "engine's partner disable"});
    Ship.SetActive(true);
    World->FixedUpdate(1.0f);

    // Destroyed while running: disabled first, then destroyed, in the entity's order
    Log.SetNum(0);
    CHECK(Ship.GetBehaviors().Num() == 3);
    Ship.Destroy();
    CHECK(Log == TArray<FString>{"engine disable", "engine destroy", "shield disable", "shield destroy", "engine's partner disable", "engine's partner destroy"});
}

TEST_CASE("A behavior is freed only after its OnDestroy ended, also when that loops over the world and destroys others")
{
    for (const FStringView Way : {FStringView("Step"), FStringView("Destroy"), FStringView("Loop"), FStringView("Remove"), FStringView("Clear")})
    {
        CAPTURE(Way);
        TArray<FString> Log;
        TUniquePtr<MWorld> World = MWorld::Create();
        const MEntity Helper = World->CreateEntity("Helper");
        const MEntity Ship = World->CreateEntity("Ship");
        Ship.AddComponent<FCounterComponent>();
        MFarewell& Farewell = Ship.AddBehavior<MFarewell>(Log, Helper, Way == "Step");
        World->FixedUpdate(1.0f / 60.0f);
        if (Way == "Destroy")
        {
            Ship.Destroy();
        }
        else if (Way == "Loop")
        {
            World->Each<FCounterComponent>([](MEntity Entity, const FCounterComponent&)
            {
                Entity.Destroy();
            });
        }
        else if (Way == "Remove")
        {
            Ship.RemoveBehavior(Farewell);
        }
        else if (Way == "Clear")
        {
            World->Clear();
        }
        CHECK(Log == TArray<FString>{"went", "freed"});
        CHECK_FALSE(Helper.IsValid());
        CHECK(Ship.IsValid() == (Way == "Remove"));
    }
}

// A subsystem that keeps a score, and counts the steps it ran
class MScoreKeeper final : public MSubsystem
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
    MScoreKeeper& Scores = Session.AddSubsystem<MScoreKeeper>(ETickGroup::PrePhysics);
    TArray<FString> Log;
    {
        TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldType::Game, &Session);
        World->CreateEntity("Counter").AddBehavior<MCount>(Log, "count");
        CHECK(World->FindSubsystem<MScoreKeeper>() == &Scores);
        World->FindSubsystem<MScoreKeeper>()->Score = 7;
        World->FixedUpdate(1.0f / 60.0f);
        World->FixedUpdate(1.0f / 60.0f);
    }
    CHECK(Scores.Starts == 1);
    CHECK(Scores.Steps == 2);

    // A new world, as when Play starts again: the session's subsystem kept its state
    TUniquePtr<MWorld> Next = MWorld::Create(nullptr, EWorldType::Game, &Session);
    CHECK(Next->FindSubsystem<MScoreKeeper>()->Score == 7);

    // It starts once in this world too, before its first step here
    Next->FixedUpdate(1.0f / 60.0f);
    Next->FixedUpdate(1.0f / 60.0f);
    CHECK(Scores.Starts == 2);
    CHECK(Scores.Steps == 4);

    // A world subsystem of the same type goes first, and lives only as long as its world
    MScoreKeeper& Own = Next->AddSubsystem<MScoreKeeper>(ETickGroup::Late);
    CHECK(Next->FindSubsystem<MScoreKeeper>() == &Own);
    CHECK(Session.FindSubsystem<MScoreKeeper>() == &Scores);
    TUniquePtr<MWorld> Alone = MWorld::Create();
    CHECK(Alone->FindSubsystem<MScoreKeeper>() == nullptr);
}

// A program's own object that the session is seeded with
struct FTestClock final
{
    /** The seconds that went by */
    float Seconds = 0.0f;

    /** What the keeper did, in order */
    TArray<FString> Log;
};

// A session subsystem that logs its life and moves the seeded clock in its frame phase
class MPhaseKeeper final : public MSubsystem
{
public: // Functions
    void Initialize(MSession& Session) override
    {
        Clock = &Session.GetSubsystem<FTestClock>();
        Session.GetSubsystem<MScoreKeeper>().Score = 1;
        Clock->Log.Add("initialize");
    }

    void Deinitialize() override { Clock->Log.Add("deinitialize"); }

    void OnStart(MWorld&) override { Clock->Log.Add("start"); }

    void OnFrame(float DeltaTime) override { Clock->Seconds += DeltaTime; }

    void OnPaused(bool bPaused) override { Clock->Log.Add(bPaused ? "paused" : "goes on"); }

private: // Variables
    /** The clock it moves on and writes into */
    FTestClock* Clock = nullptr;
};

TEST_CASE("A session makes its registered subsystems when it starts; a frame phase runs without a world")
{
    MComponentRegistry Types;
    FSubsystemType PhaseKeeper;
    PhaseKeeper.Scope = ESubsystemScope::Session;
    PhaseKeeper.Phase = EFramePhase::AfterWorld;
    Types.RegisterSubsystem<MPhaseKeeper>(MoveTemp(PhaseKeeper));
    FTestClock Clock;
    const TArray<FString>& Log = Clock.Log;
    MSession Session;
    Session.Seed(Clock);
    MScoreKeeper& Scores = Session.AddSubsystem<MScoreKeeper>(ETickGroup::PrePhysics);
    CHECK(Session.FindSubsystem<MPhaseKeeper>() == nullptr);
    Session.Start(Types);
    CHECK(Session.IsStarted());
    CHECK(Scores.Score == 1);
    CHECK(Log == TArray<FString>{"initialize"});

    // Only its phase runs it, with the time it is given
    Session.RunPhase(EFramePhase::BeginFrame, 1.0f);
    Session.RunPhase(EFramePhase::AfterWorld, 0.5f);
    CHECK(Clock.Seconds == 0.5f);

    // Worlds neither make it nor start it; pausing reaches it through the session
    {
        TUniquePtr<MWorld> World = MWorld::Create(&Types, EWorldType::Game, &Session);
        World->FixedUpdate(1.0f / 60.0f);
        CHECK(World->FindSubsystem<MPhaseKeeper>() == &Session.GetSubsystem<MPhaseKeeper>());
        Session.SetPaused(true);
    }
    Session.Stop();
    CHECK_FALSE(Session.IsStarted());
    CHECK(Session.FindSubsystem<MScoreKeeper>() == nullptr);
    CHECK(Session.FindSubsystem<FTestClock>() == &Clock);
    CHECK(Log == TArray<FString>{"initialize", "paused", "deinitialize"});
}

// A service that reads its settings in Initialize and again after each change
class MSettingsReader final : public MSubsystem
{
public: // Functions
    void Initialize(MSession& Session) override
    {
        Settings = &Session.GetSubsystem<MSettings>();
        Speed = Settings->GetSettings<FTestServiceSettings>().Speed;
    }

    void OnSettingsChanged(const FStructInfo& Struct) override
    {
        if (&Struct == &FReflection::GetStruct<FTestServiceSettings>())
        {
            Speed = Settings->GetSettings<FTestServiceSettings>().Speed;
        }
    }

public: // Variables
    const MSettings* Settings = nullptr;
    float Speed = 0.0f;
};

TEST_CASE("A session subsystem reads its settings in Initialize and hears of each change until the session stops")
{
    MSettings Settings;
    static_cast<void>(Settings.Register<FTestServiceSettings>());
    REQUIRE(Settings.SetValue("test.Speed", "2", ESettingLayer::Project).IsOk());
    MSession Session;
    Session.Seed(Settings);
    MSettingsReader& Reader = Session.AddSubsystem<MSettingsReader>(ETickGroup::PrePhysics);
    Session.Start();
    CHECK(Reader.Speed == 2.0f);

    REQUIRE(Settings.SetValue("test.Speed", "3", ESettingLayer::Console).IsOk());
    CHECK(Reader.Speed == 3.0f);
    Session.Stop();
    CHECK(Settings.SetValue("test.Speed", "4", ESettingLayer::Console).IsOk());
}

// A subsystem that says it still builds something while bBuilding is set
class MBuilder final : public MSubsystem
{
public: // Functions
    bool IsLoading() const override { return bBuilding; }

public: // Variables
    bool bBuilding = true;
};

TEST_CASE("A world is still loading while a subsystem builds or has not started yet")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    CHECK_FALSE(World->IsLoading());
    MBuilder& Builder = World->AddSubsystem<MBuilder>(ETickGroup::PrePhysics);
    Builder.bBuilding = false;
    CHECK(World->IsLoading());
    World->FixedUpdate(1.0f / 60.0f);
    CHECK_FALSE(World->IsLoading());
    Builder.bBuilding = true;
    CHECK(World->IsLoading());
}

TEST_CASE("Destroying inside a step waits for its end, and takes the children along")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Ship = World->CreateEntity("Ship");
    const MEntity Flame = World->CreateEntity("Flame");
    REQUIRE(Flame.SetParent(Ship));
    Ship.AddComponent<FCounterComponent>();
    World->CreateEntity("Rock");

    // Destroying more than once, or a child too, is the same as once
    int32 SeenInLoop = 0;
    World->Each<FCounterComponent>([&SeenInLoop, Flame](MEntity Entity, const FCounterComponent&)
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
    const MEntity Ship = World->CreateEntity("Ship");
    const MEntity Flame = World->CreateEntity("Flame");
    FTransformComponent ShipTransform;
    ShipTransform.Local.Location = FVector(100.0f, 0.0f, 0.0f);
    ShipTransform.Local.Rotation = FRotator(0.0f, 90.0f, 0.0f).ToQuat();
    Ship.AddComponent(ShipTransform);
    Flame.AddComponent<FTransformComponent>().Local.Location = FVector(-50.0f, 0.0f, 0.0f);
    REQUIRE(Flame.SetParent(Ship));
    CHECK_FALSE(Ship.SetParent(Flame));
    CHECK(Flame.GetParent() == Ship);
    CHECK(Ship.FindChild("Flame") == Flame);
    CHECK_FALSE(Ship.FindChild("Ship").IsValid());
    CHECK_FALSE(Flame.FindChild("Flame").IsValid());

    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Flame.GetComponent<FTransformComponent>().World.Location.Equals(FVector(100.0f, -50.0f, 0.0f)));
    CHECK(Flame.GetComponent<FTransformComponent>().PreviousWorld.Location.Equals(FVector(100.0f, -50.0f, 0.0f)));

    Ship.EditComponent<FTransformComponent>().Local.Location = FVector(200.0f, 0.0f, 0.0f);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Flame.GetComponent<FTransformComponent>().World.Location.Equals(FVector(200.0f, -50.0f, 0.0f)));
    CHECK(Flame.GetComponent<FTransformComponent>().PreviousWorld.Location.Equals(FVector(100.0f, -50.0f, 0.0f)));

    REQUIRE(Flame.SetParent(MEntity()));
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Flame.GetComponent<FTransformComponent>().World.Location.Equals(FVector(-50.0f, 0.0f, 0.0f)));

    // A teleport does not blend from the old place, nor do the entities under it
    REQUIRE(Flame.SetParent(Ship));
    World->FixedUpdate(1.0f / 60.0f);
    Ship.EditComponent<FTransformComponent>().Local.Location = FVector(5000.0f, 0.0f, 0.0f);
    Ship.EditComponent<FTransformComponent>().bTeleport = true;
    World->FixedUpdate(1.0f / 60.0f);
    CHECK(Ship.GetComponent<FTransformComponent>().PreviousWorld.Location.Equals(FVector(5000.0f, 0.0f, 0.0f)));
    CHECK(Flame.GetComponent<FTransformComponent>().PreviousWorld.Location.Equals(Flame.GetComponent<FTransformComponent>().World.Location));
    CHECK(Flame.GetComponent<FTransformComponent>().bLastMoveTeleported);

    // The next move blends again
    Ship.EditComponent<FTransformComponent>().Local.Location = FVector(5100.0f, 0.0f, 0.0f);
    World->FixedUpdate(1.0f / 60.0f);
    CHECK_FALSE(Flame.GetComponent<FTransformComponent>().bLastMoveTeleported);
    CHECK(Ship.GetComponent<FTransformComponent>().PreviousWorld.Location.Equals(FVector(5000.0f, 0.0f, 0.0f)));
}

TEST_CASE("The top-down plane maps 2D right to world +Y, 2D up to world +X, and angles to yaw")
{
    CHECK(FScenePlane().FromPlane(FVector2(3.0f, 5.0f)).Equals(FVector(5.0f, 3.0f, 0.0f)));
    CHECK(FScenePlane().ToPlane(FVector(5.0f, 3.0f, 7.0f)).Equals(FVector2(3.0f, 5.0f)));

    // Facing up on screen is facing world forward, no yaw
    CHECK(FScenePlane().FromPlaneAngle(FMath::Pi * 0.5f).Equals(FQuat::Identity()));
    CHECK(FScenePlane().FromPlaneAngle(0.0f).Equals(FRotator(0.0f, 90.0f, 0.0f).ToQuat()));
    CHECK(FScenePlane().ToPlaneAngle(FScenePlane().FromPlaneAngle(2.5f)) == doctest::Approx(2.5f));
}

TEST_CASE("The side plane maps 2D right to world +Y, 2D up to world +Z, depth to X, and angles to roll")
{
    FScenePlane Side;
    Side.Plane = EScenePlane::Side;
    CHECK(Side.FromPlane(FVector2(3.0f, 5.0f), 7.0f).Equals(FVector(7.0f, 3.0f, 5.0f)));
    CHECK(Side.ToPlane(FVector(7.0f, 3.0f, 5.0f)).Equals(FVector2(3.0f, 5.0f)));
    CHECK(Side.GetDepth(FVector(7.0f, 3.0f, 5.0f)) == 7.0f);

    // An unturned entity faces the screen's right; a quarter turn faces up
    CHECK(Side.ToPlaneAngle(FQuat::Identity()) == doctest::Approx(0.0f));
    CHECK(Side.FromPlaneAngle(0.0f).Equals(FQuat::Identity()));
    CHECK(Side.FromPlaneAngle(FMath::Pi * 0.5f).RotateVector(FVector::Right()).Equals(FVector::Up()));
    CHECK(Side.ToPlaneAngle(Side.FromPlaneAngle(2.5f)) == doctest::Approx(2.5f));
}

TEST_CASE("An entity's world transform can be computed now, through its parents' local transforms")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Base = World->CreateEntity("Base");
    FTransformComponent BaseTransform;
    BaseTransform.Local.Location = FVector(100.0f, 0.0f, 0.0f);
    BaseTransform.Local.Scale = FVector(2.0f, 2.0f, 2.0f);
    Base.AddComponent(BaseTransform);
    const MEntity Arm = World->CreateEntity("Arm");
    Arm.AddComponent<FTransformComponent>().Local.Location = FVector(10.0f, 0.0f, 0.0f);
    REQUIRE(Arm.SetParent(Base));
    CHECK(Arm.ComputeWorldTransform().Location.Equals(FVector(120.0f, 0.0f, 0.0f)));
    CHECK(World->CreateEntity("Bare").ComputeWorldTransform().Equals(FTransform::Identity()));
}

TEST_CASE("The world finds entities by lasting id and children by name, as ids and parents change")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Base = World->CreateEntity("Base");
    const MEntity Rock = World->CreateEntity("Rock");
    const MEntity Crystal = World->CreateEntity("Crystal");
    const FEntityId RockId = FEntityId::New();
    Rock.SetId(RockId);
    CHECK(World->FindById(RockId) == Rock);

    const FEntityId NewId = FEntityId::New();
    Rock.SetId(NewId);
    CHECK_FALSE(World->FindById(RockId).IsValid());
    CHECK(World->FindById(NewId) == Rock);

    REQUIRE(Crystal.SetParent(Rock));
    CHECK(Rock.FindChild("Crystal") == Crystal);
    REQUIRE(Crystal.SetParent(Base));
    CHECK_FALSE(Rock.FindChild("Crystal").IsValid());
    CHECK(Base.GetChildren() == TArray<MEntity>{Crystal});

    // Destroying the base takes the crystal along, and both leave the indexes
    Crystal.SetId(RockId);
    Base.Destroy();
    CHECK_FALSE(Crystal.IsValid());
    CHECK_FALSE(World->FindById(RockId).IsValid());
    CHECK(World->FindById(NewId) == Rock);
    CHECK(Rock.GetChildren().IsEmpty());
}

TEST_CASE("An event reaches behaviors that are on, and forgets the ones that are gone")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Rock = World->CreateEntity("Rock");
    TBehaviorEvent<int32> Event;
    MWorldTestListener& First = Rock.AddBehavior<MWorldTestListener>();
    MWorldTestListener& Second = Rock.AddBehavior<MWorldTestListener>();
    Event.Add(&First, &MWorldTestListener::OnHeard);
    Event.Add(&Second, &MWorldTestListener::OnHeard);

    Event.Broadcast(*World, 2);
    CHECK(First.Heard == 2);
    CHECK(Second.Heard == 2);

    // Switched off, it hears nothing; removed, its binding goes, and a new behavior does not get it
    Second.SetEnabled(false);
    Event.Broadcast(*World, 3);
    CHECK(First.Heard == 5);
    CHECK(Second.Heard == 2);
    Rock.RemoveBehavior(First);
    MWorldTestListener& Third = Rock.AddBehavior<MWorldTestListener>();
    Event.Broadcast(*World, 4);
    CHECK(Third.Heard == 0);
    Event.Remove(Second);
    CHECK(Event.IsEmpty());
}

// Keeps the last origin shift it heard of
class MOriginListener final : public MSubsystem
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
    MOriginListener& Listener = World->AddSubsystem<MOriginListener>(ETickGroup::PrePhysics);
    MEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<FTransformComponent>().Local.Location = FVector(100000.0f, 0.0f, 0.0f);
    MEntity Child = World->CreateEntity("Child");
    Child.AddComponent<FTransformComponent>().Local.Location = FVector(10.0f, 0.0f, 0.0f);
    Child.SetParent(Parent);
    World->FixedUpdate(1.0f / 60.0f);

    World->ShiftOrigin(FVector(100000.0f, 0.0f, 0.0f));
    CHECK(World->GetOrigin() == FDoubleVector(100000.0, 0.0, 0.0));
    CHECK(Parent.GetComponent<FTransformComponent>().Local.Location.Equals(FVector::Zero()));
    CHECK(Child.GetComponent<FTransformComponent>().Local.Location.Equals(FVector(10.0f, 0.0f, 0.0f)));
    CHECK(Child.GetComponent<FTransformComponent>().World.Location.Equals(FVector(10.0f, 0.0f, 0.0f)));
    CHECK(Child.GetComponent<FTransformComponent>().PreviousWorld.Location.Equals(FVector(10.0f, 0.0f, 0.0f)));
    CHECK(Listener.Heard.Equals(FVector(100000.0f, 0.0f, 0.0f)));
    CHECK(World->ToUniverse(FVector::Zero()) == FDoubleVector(100000.0, 0.0, 0.0));
    CHECK(World->FromUniverse(FDoubleVector(100010.0, 0.0, 0.0)).Equals(FVector(10.0f, 0.0f, 0.0f)));
}

TEST_CASE("Moving the origin moves an entity whose parent has no transform like a top entity")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Group = World->CreateEntity("Rocks");
    const MEntity Rock = World->CreateEntity("Rock");
    Rock.AddComponent<FTransformComponent>().Local.Location = FVector(1000.0f, 0.0f, 0.0f);
    REQUIRE(Rock.SetParent(Group));
    const MEntity Moss = World->CreateEntity("Moss");
    Moss.AddComponent<FTransformComponent>().Local.Location = FVector(10.0f, 0.0f, 0.0f);
    REQUIRE(Moss.SetParent(Rock));
    World->FixedUpdate(1.0f / 60.0f);

    World->ShiftOrigin(FVector(1000.0f, 0.0f, 0.0f));
    CHECK(Rock.GetComponent<FTransformComponent>().World.Location.Equals(FVector::Zero()));
    CHECK(Rock.GetComponent<FTransformComponent>().PreviousWorld.Location.Equals(FVector::Zero()));
    CHECK(World->ToUniverse(Rock.GetComponent<FTransformComponent>().World.Location) == FDoubleVector(1000.0, 0.0, 0.0));
    CHECK(Moss.GetComponent<FTransformComponent>().Local.Location.Equals(FVector(10.0f, 0.0f, 0.0f)));
    CHECK(Moss.GetComponent<FTransformComponent>().World.Location.Equals(FVector(10.0f, 0.0f, 0.0f)));
}

TEST_CASE("With a shift distance set, the origin follows the view camera in whole meters")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    MEntity Settings = World->CreateEntity("Settings");
    Settings.AddComponent<FSceneSettingsComponent>().OriginShiftDistance = 1000.0f;
    MEntity Camera = World->CreateEntity("Camera");
    Camera.AddComponent<FTransformComponent>().Local.Location = FVector(500.0f, 0.0f, 0.0f);
    Camera.AddComponent<FCameraComponent>();
    World->FixedUpdate(1.0f / 60.0f);
    World->Update(1.0f / 60.0f);
    CHECK(World->GetOrigin() == FDoubleVector());

    Camera.EditComponent<FTransformComponent>().Local.Location = FVector(2040.0f, -1260.0f, 0.0f);
    World->FixedUpdate(1.0f / 60.0f);
    World->Update(1.0f / 60.0f);
    CHECK(World->GetOrigin() == FDoubleVector(2000.0, -1300.0, 0.0));
    CHECK(Camera.GetComponent<FTransformComponent>().World.Location.Equals(FVector(40.0f, 40.0f, 0.0f)));
}

TEST_CASE("The view camera is the active camera of highest priority on an active entity")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    MEntity Low = World->CreateEntity("Low");
    Low.AddComponent<FTransformComponent>();
    Low.AddComponent<FCameraComponent>();
    MEntity High = World->CreateEntity("High");
    High.AddComponent<FTransformComponent>();
    High.AddComponent<FCameraComponent>().Priority = 1;
    CHECK(World->FindViewCamera() == High);

    // A camera on an entity that is off is not looked through, nor heard from
    High.SetActive(false);
    CHECK(World->FindViewCamera() == Low);
    High.SetActive(true);
    High.EditComponent<FCameraComponent>().bActive = false;
    CHECK(World->FindViewCamera() == Low);
}

// A world subsystem that finds the seeded clock, and works without it
class MClockReader final : public MSubsystem
{
public: // Functions
    void Initialize(MSession& Session) override
    {
        bInitialized = true;
        Clock = Session.FindSubsystem<FTestClock>();
    }

public: // Variables
    /** True once Initialize ran */
    bool bInitialized = false;

    /** The clock it found, or null */
    FTestClock* Clock = nullptr;
};

TEST_CASE("A world made without a session initializes its subsystems with an empty one")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MClockReader& Reader = World->AddSubsystem<MClockReader>(ETickGroup::PrePhysics);
    CHECK(Reader.bInitialized);
    CHECK(Reader.Clock == nullptr);
    World->Update(0.1f);
}

// A subsystem that writes its name into a log when it deinitializes
class MEndingTestSubsystem final : public MSubsystem
{
public: // Functions
    /** A subsystem that writes Name into Log */
    MEndingTestSubsystem(TArray<FString>& InLog, FStringView InName)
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
class MOtherEndingTestSubsystem final : public MSubsystem
{
public: // Functions
    /** A subsystem that writes "Second" into Log */
    explicit MOtherEndingTestSubsystem(TArray<FString>& InLog)
        : Log(InLog)
    {
    }

    void Deinitialize() override { Log.Add("Second"); }

private: // Variables
    /** Where it writes */
    TArray<FString>& Log;
};

TEST_CASE("A world's subsystems deinitialize in the reverse order they initialized, whatever their tick groups")
{
    TArray<FString> Log;
    {
        TUniquePtr<MWorld> World = MWorld::Create();
        World->AddSubsystem<MEndingTestSubsystem>(ETickGroup::Late, Log, "First");
        World->AddSubsystem<MOtherEndingTestSubsystem>(ETickGroup::PrePhysics, Log);
        World->FixedUpdate(1.0f / 60.0f);
    }
    CHECK(Log == TArray<FString>{"Second", "First"});
}
