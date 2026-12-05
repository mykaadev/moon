#include "Physics2D/MPhysics2D.h"
#include "Jobs/MJobSystem.h"
#include "Debug/MDebugDraw.h"
#include "Physics2D/Debug/FPhysics2DDebug.h"
#include "Components/Data/Components.h"
#include "World/FScenePlane.h"

#include <doctest/doctest.h>

// A world with 2D physics, stepped at 60 steps a second, as the application steps a game
class FPhysicsTest final
{
public: // Functions
    /** A world with physics, and World Settings with Gravity, on Plane */
    explicit FPhysicsTest(FVector2 Gravity = {}, MJobSystem* Jobs = nullptr, EScenePlane Plane = EScenePlane::TopDown)
        : World(MWorld::Create())
        , Physics(World->AddSubsystem<MPhysics2D>(ETickGroup::Physics, Jobs))
    {
        const MEntity Settings = World->CreateEntity("World Settings");
        Settings.Add<FSceneSettingsComponent>({.Plane = Plane});
        Settings.Add<FPhysics2DSettings>({.Gravity = Gravity});
    }

    /** An entity at Position on the 2D plane, in centimeters */
    [[nodiscard]] MEntity Make(FStringView Name, FVector2 Position) const
    {
        const MEntity Entity = World->CreateEntity(Name);
        Entity.Add<FTransformComponent>();
        Entity.Edit<FTransformComponent>().Local.Location = FScenePlane{}.FromPlane(Position);
        return Entity;
    }

    /** Takes Steps fixed steps */
    void Step(int32 Steps = 1) const
    {
        for (int32 Index = 0; Index < Steps; ++Index)
        {
            World->FixedUpdate(1.0f / 60.0f);
        }
    }

    /** Where Entity is on the 2D plane, in centimeters */
    [[nodiscard]] static FVector2 GetPosition(MEntity Entity) { return FScenePlane{}.ToPlane(Entity.Get<FTransformComponent>().Local.Location); }

public: // Variables
    /** The world */
    TUniquePtr<MWorld> World;

    /** Its physics */
    MPhysics2D& Physics;
};

TEST_CASE("A dynamic body falls with the scene's gravity, in centimeters, and rests on a static box")
{
    const FPhysicsTest Test({0.0f, -980.0f});
    // A floor turned to face right, so its length lies along the 2D x axis
    const MEntity Floor = Test.Make("Floor", {0.0f, 0.0f});
    Floor.Edit<FTransformComponent>().Local.Rotation = FScenePlane{}.FromPlaneAngle(0.0f);
    Floor.Add<FCollider2DComponent>({.Shape = ECollider2DShape::Box, .Size = {2000.0f, 100.0f}});
    const MEntity Ball = Test.Make("Ball", {0.0f, 500.0f});
    Ball.Add<FBody2DComponent>();
    Ball.Add<FCollider2DComponent>({.Radius = 50.0f});

    // Half a second of free fall: y = 500 - 980 * 0.5^2 / 2, within the error of stepping
    Test.Step(30);
    CHECK(FPhysicsTest::GetPosition(Ball).Y == doctest::Approx(500.0f - 122.5f).epsilon(0.02));
    CHECK(Ball.Get<FBody2DComponent>().Velocity.Y == doctest::Approx(-490.0f).epsilon(0.02));

    // Then it rests on the floor: its center one radius above the floor's top
    Test.Step(180);
    CHECK(FPhysicsTest::GetPosition(Ball).Y == doctest::Approx(100.0f).epsilon(0.02));
    CHECK(FMath::Abs(FPhysicsTest::GetPosition(Ball).X) < 0.01f);
    CHECK(Test.Physics.IsTouching(Ball, Floor));
    CHECK(FPhysicsTest::GetPosition(Floor) == FVector2{0.0f, 0.0f});
}

TEST_CASE("A kinematic body moves at its velocity, and a transform that gameplay sets moves a body at once")
{
    const FPhysicsTest Test;
    const MEntity Platform = Test.Make("Platform", {0.0f, 0.0f});
    Platform.Add<FBody2DComponent>({.Type = EBody2DType::Kinematic, .Velocity = {100.0f, 0.0f}, .AngularVelocity = 90.0f});
    Test.Step(60);
    CHECK(FPhysicsTest::GetPosition(Platform).X == doctest::Approx(100.0f).epsilon(0.001));
    // It started facing up, a quarter turn from the 2D x axis, and turned another quarter
    CHECK(FScenePlane{}.ToPlaneAngle(Platform.Get<FTransformComponent>().Local.Rotation) == doctest::Approx(FMath::Pi).epsilon(0.001));

    Platform.Edit<FTransformComponent>().Local.Location = FScenePlane{}.FromPlane({1000.0f, 0.0f});
    Platform.Edit<FBody2DComponent>().Velocity = {0.0f, 60.0f};
    Test.Step();
    CHECK(FPhysicsTest::GetPosition(Platform).X == doctest::Approx(1000.0f));
    CHECK(FPhysicsTest::GetPosition(Platform).Y == doctest::Approx(1.0f).epsilon(0.001));
}

TEST_CASE("A bounce keeps the restitution's share of the speed, and the contact is reported once")
{
    const FPhysicsTest Test;
    // A wall that is not turned faces up: 1000 long up the screen, 100 across
    const MEntity Wall = Test.Make("Wall", {300.0f, 0.0f});
    Wall.Add<FCollider2DComponent>({.Shape = ECollider2DShape::Box, .Size = {1000.0f, 100.0f}});
    const MEntity Ball = Test.Make("Ball", {0.0f, 0.0f});
    Ball.Add<FBody2DComponent>({.Velocity = {600.0f, 0.0f}});
    Ball.Add<FCollider2DComponent>({.Radius = 25.0f, .Friction = 0.0f, .Restitution = 0.5f});

    int32 Reported = 0;
    for (int32 Step = 0; Step < 60; ++Step)
    {
        Test.Step();
        for (const FContact2D& Contact : Test.Physics.GetContacts())
        {
            const bool bPair = (Contact.A == Ball && Contact.B == Wall) || (Contact.A == Wall && Contact.B == Ball);
            Reported += bPair ? 1 : 0;

            // Where they touch: the wall's face, 50 cm before its center; the direction runs along the 2D x axis
            CHECK(Contact.Point.X == doctest::Approx(250.0f).epsilon(0.02));
            CHECK(FMath::Abs(Contact.Normal.X) == doctest::Approx(1.0f).epsilon(0.01));
        }
    }
    CHECK(Reported == 1);
    CHECK(Ball.Get<FBody2DComponent>().Velocity.X == doctest::Approx(-300.0f).epsilon(0.05));
    CHECK(FPhysicsTest::GetPosition(Ball).X < 250.0f);
}

TEST_CASE("A sensor notices a body that goes through it, and touches nothing")
{
    const FPhysicsTest Test;
    const MEntity Zone = Test.Make("Zone", {200.0f, 0.0f});
    Zone.Add<FCollider2DComponent>({.Radius = 60.0f, .bSensor = true});
    const MEntity Ship = Test.Make("Ship", {0.0f, 0.0f});
    Ship.Add<FBody2DComponent>({.Velocity = {600.0f, 0.0f}});
    Ship.Add<FCollider2DComponent>({.Radius = 20.0f});

    bool bEntered = false;
    bool bWasInside = false;
    for (int32 Step = 0; Step < 60; ++Step)
    {
        Test.Step();
        for (const FContact2D& Contact : Test.Physics.GetContacts())
        {
            bEntered = bEntered || (Contact.A == Zone && Contact.B == Ship);
        }
        bWasInside = bWasInside || Test.Physics.IsTouching(Zone, Ship);
    }
    CHECK(bEntered);
    CHECK(bWasInside);
    CHECK_FALSE(Test.Physics.IsTouching(Zone, Ship));
    CHECK(Ship.Get<FBody2DComponent>().Velocity.X == doctest::Approx(600.0f));
}

// A behavior that counts what goes into its entity's sensor, and what leaves
class MPhysicsTestGate final : public MBehavior
{
public: // Functions
    void OnSetup() override
    {
        FBody2DEvents& Events = GetEntity().FindOrAdd<FBody2DEvents>();
        Events.OnTouchBegin.Add(this, &MPhysicsTestGate::OnEntered);
        Events.OnTouchEnd.Add(this, &MPhysicsTestGate::OnLeft);
    }

    void OnEntered(const FTouch2D& Touch)
    {
        ++Entered;
        Visitor = Touch.Other;
        Normal = Touch.Normal;
    }

    void OnLeft(MEntity Other) { Left += Other == Visitor ? 1 : 0; }

public: // Variables
    /** How many times a body went in */
    int32 Entered = 0;

    /** How many times the last visitor left */
    int32 Left = 0;

    /** The last body that went in */
    MEntity Visitor;

    /** The direction from the sensor to the last visitor */
    FVector2 Normal;
};

TEST_CASE("Behaviors hear their entity's touches after the physics step, and a removed behavior hears nothing")
{
    const FPhysicsTest Test;
    const MEntity Zone = Test.Make("Zone", {200.0f, 0.0f});
    Zone.Add<FCollider2DComponent>({.Radius = 60.0f, .bSensor = true});
    const MEntity Ship = Test.Make("Ship", {0.0f, 0.0f});
    Ship.Add<FBody2DComponent>({.Velocity = {600.0f, 0.0f}});
    Ship.Add<FCollider2DComponent>({.Radius = 20.0f});
    MPhysicsTestGate& Gate = Zone.AddBehavior<MPhysicsTestGate>();
    MPhysicsTestGate& Gone = Ship.AddBehavior<MPhysicsTestGate>();
    Test.Step();
    Ship.RemoveBehavior(Gone);

    Test.Step(60);
    CHECK(Gate.Entered == 1);
    CHECK(Gate.Visitor == Ship);
    CHECK(Gate.Normal.X < -0.9f);
    CHECK(Gate.Left == 1);
    CHECK(Ship.Get<FBody2DEvents>().OnTouchBegin.IsEmpty());
}

TEST_CASE("Bodies follow their entities: switched off, destroyed or changed")
{
    const FPhysicsTest Test;
    const MEntity Rock = Test.Make("Rock", {0.0f, 0.0f});
    Rock.Add<FCollider2DComponent>();
    const MEntity Ship = Test.Make("Ship", {500.0f, 0.0f});
    Ship.Add<FBody2DComponent>({.Velocity = {10.0f, 0.0f}});
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 2);

    // A changed collider makes the body again, where the entity is now
    Ship.Add<FCollider2DComponent>({.Radius = 30.0f});
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 2);
    CHECK(Ship.Get<FBody2DComponent>().Velocity.X == doctest::Approx(10.0f));

    Rock.SetActive(false);
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 1);
    Rock.SetActive(true);
    Ship.Destroy();
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 1);
}

TEST_CASE("The physics' debug categories draw colliders from their components: a sensor is a trigger, a collider without a body is static")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    FPhysics2DDebug::AddCategories(Debug);
    const MEntity Wall = World->CreateEntity("Wall");
    Wall.Add<FTransformComponent>();
    Wall.Add<FCollider2DComponent>({.Shape = ECollider2DShape::Box});
    const MEntity Zone = World->CreateEntity("Zone");
    Zone.Add<FTransformComponent>();
    Zone.Add<FCollider2DComponent>({.bSensor = true});
    World->RefreshTransforms();
    TArray<FDebugShape> Shapes;
    FPhysics2DDebug::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.IsEmpty());
    Debug.SetShown(FPhysics2DDebug::Triggers, true);
    FPhysics2DDebug::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    REQUIRE(Shapes.Num() == 1);
    CHECK(Shapes[0].Kind == EDebugShape::Circle);
}

TEST_CASE("The physics gives the same result, to the bit, with workers and without")
{
    // A pile of dynamic circles falling onto a static floor, enough bodies for Box2D to split its work
    const auto Run = [](MJobSystem* Jobs)
    {
        FPhysicsTest Test({0.0f, -980.0f}, Jobs);
        const MEntity Floor = Test.Make("Floor", {0.0f, -500.0f});
        Floor.Add<FCollider2DComponent>({.Shape = ECollider2DShape::Box, .Size = {4000.0f, 100.0f}});
        TArray<MEntity> Balls;
        for (int32 Index = 0; Index < 400; ++Index)
        {
            const MEntity Ball = Test.Make("Ball", {static_cast<float>(Index % 20) * 60.0f - 600.0f, static_cast<float>(Index / 20) * 60.0f});
            Ball.Add<FBody2DComponent>({.Type = EBody2DType::Dynamic});
            Ball.Add<FCollider2DComponent>({.Radius = 25.0f});
            Balls.Add(Ball);
        }
        Test.Step(120);
        TArray<FVector2> Positions;
        for (const MEntity Ball : Balls)
        {
            Positions.Add(FPhysicsTest::GetPosition(Ball));
        }
        return Positions;
    };
    const TArray<FVector2> Alone = Run(nullptr);
    MJobSystem Jobs(3);
    const TArray<FVector2> Shared = Run(&Jobs);
    REQUIRE(Alone.Num() == Shared.Num());
    int32 Different = 0;
    for (int32 Index = 0; Index < Alone.Num(); ++Index)
    {
        Different += Alone[Index].X == Shared[Index].X && Alone[Index].Y == Shared[Index].Y ? 0 : 1;
    }
    CHECK(Different == 0);
}

TEST_CASE("A body under a parent is simulated where it is in the world, and written back relative to its parent")
{
    const FPhysicsTest Test({0.0f, -980.0f});
    const MEntity Floor = Test.Make("Floor", {0.0f, 0.0f});
    Floor.Edit<FTransformComponent>().Local.Rotation = FScenePlane{}.FromPlaneAngle(0.0f);
    Floor.Add<FCollider2DComponent>({.Shape = ECollider2DShape::Box, .Size = {2000.0f, 100.0f}});
    const MEntity Holder = Test.Make("Holder", {300.0f, 500.0f});
    const MEntity Ball = Test.Make("Ball", {0.0f, 0.0f});
    REQUIRE(Ball.SetParent(Holder));
    Ball.Add<FBody2DComponent>();
    Ball.Add<FCollider2DComponent>({.Radius = 50.0f});

    // It rests on the floor in the world: one radius above the floor's top, under the holder
    Test.Step(240);
    CHECK(FScenePlane{}.ToPlane(Ball.ComputeWorldTransform().Location).Y == doctest::Approx(100.0f).epsilon(0.02));
    CHECK(FPhysicsTest::GetPosition(Ball).Y == doctest::Approx(-400.0f).epsilon(0.02));
    CHECK(FMath::Abs(FPhysicsTest::GetPosition(Ball).X) < 0.01f);
    CHECK(Test.Physics.IsTouching(Ball, Floor));
}

TEST_CASE("On the side plane, gravity pulls along world -Z and the depth is kept")
{
    const FPhysicsTest Test({0.0f, -980.0f}, nullptr, EScenePlane::Side);
    const FScenePlane Side{.Plane = EScenePlane::Side};
    const MEntity Ball = Test.World->CreateEntity("Ball");
    Ball.Add<FTransformComponent>({.Local = {Side.FromPlane({40.0f, 500.0f}, 7.0f), FQuat::Identity(), FVector::One()}});
    Ball.Add<FBody2DComponent>();
    Ball.Add<FCollider2DComponent>({.Radius = 50.0f});

    // Half a second of free fall, along world Z
    Test.Step(30);
    const FVector Location = Ball.Get<FTransformComponent>().Local.Location;
    CHECK(Location.Z == doctest::Approx(500.0f - 122.5f).epsilon(0.02));
    CHECK(Location.Y == doctest::Approx(40.0f));
    CHECK(Location.X == 7.0f);
}
