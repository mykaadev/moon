#include "Core/Jobs/Objects/MJobSystem.h"
#include "Physics2D/Components/CBody2DComponent.h"
#include "Physics2D/Components/CCollider2DComponent.h"
#include "Physics2D/Libraries/LPhysics2DDebugLibrary.h"
#include "Physics2D/Subsystems/SPhysics2DSubsystem.h"
#include "Physics2D/Types/FBody2DEvents.h"
#include "Physics2D/Types/FPhysics2DSettings.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Debug/Types/FDebugBodies.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FScenePlane.h"

#include <doctest/doctest.h>

// A world with 2D physics, stepped at 60 steps a second, as the application steps a game
class FPhysicsTest final
{
public: // Functions
    /** A world with physics, and World Settings with Gravity, on Plane */
    explicit FPhysicsTest(FVector2 Gravity = {}, MJobSystem* Jobs = nullptr, EScenePlane Plane = EScenePlane::TopDown)
        : World(MakeWorld(Session, Jobs)),
          Physics(World->AddSubsystem<SPhysics2DSubsystem>(ETickGroup::Physics))
    {
        const FEntity Settings = World->CreateEntity("World Settings");
        Settings.AddComponent<CSceneSettingsComponent>().Plane = Plane;
        Settings.AddComponent<FPhysics2DSettings>().Gravity = Gravity;
    }

    /** An entity at Position on the 2D plane, in centimeters */
    [[nodiscard]] FEntity Make(FStringView Name, FVector2 Position) const
    {
        const FEntity Entity = World->CreateEntity(Name);
        Entity.AddComponent<CTransformComponent>();
        Entity.EditComponent<CTransformComponent>().Local.Location = FScenePlane().FromPlane(Position);
        return Entity;
    }

    /** A static box 2000 cm wide whose top is at Y 0 */
    [[nodiscard]] FEntity MakeFloor() const
    {
        const FEntity Floor = Make("Floor", FVector2(0.0f, -50.0f));
        Floor.EditComponent<CTransformComponent>().Local.Rotation = FScenePlane().FromPlaneAngle(0.0f);
        Floor.AddComponent(MakeBoxCollider(FVector2(2000.0f, 100.0f)));
        return Floor;
    }

    /** A box collider of Size, in centimeters */
    [[nodiscard]] static CCollider2DComponent MakeBoxCollider(FVector2 Size)
    {
        CCollider2DComponent Collider;
        Collider.Shape = ECollider2DShape::Box;
        Collider.Size = Size;
        return Collider;
    }

    /** A circle of Radius, in centimeters, that only notices what is inside it */
    [[nodiscard]] static CCollider2DComponent MakeSensorCollider(float Radius)
    {
        CCollider2DComponent Collider;
        Collider.Radius = Radius;
        Collider.bSensor = true;
        return Collider;
    }

    /** A world whose session holds Jobs, when not null */
    [[nodiscard]] static TUniquePtr<MWorld> MakeWorld(MSession& Session, MJobSystem* Jobs)
    {
        if (Jobs != nullptr)
        {
            Session.Seed(*Jobs);
        }
        return MWorld::Create(nullptr, EWorldType::Game, &Session);
    }

    /** Takes Steps fixed steps */
    void Step(int32 Steps = 1) const
    {
        for (int32 Index = 0; Index < Steps; ++Index)
        {
            World->FixedUpdate(1.0f / 60.0f);
        }
    }

    /** Takes Steps fixed steps and gives the average milliseconds per step in Zone */
    [[nodiscard]] double MeasureZone(FStringView Zone, int32 Steps) const
    {
        // The frame open now holds the zones of earlier steps: it is closed, then dropped
        LTraceLibrary::BeginFrame();
        LTraceLibrary::Clear();
        for (int32 Index = 0; Index < Steps; ++Index)
        {
            Step();
            LTraceLibrary::BeginFrame();
        }
        double Total = 0.0;
        LTraceLibrary::ReadFrames([Zone, &Total](TArrayView<const FTraceFrame> Frames)
        {
            for (const FTraceFrame& Frame : Frames)
            {
                for (const FTraceTimer& Timer : LTraceLibrary::ComputeTimers(Frame))
                {
                    Total += Timer.Name == Zone ? Timer.InclusiveMilliseconds : 0.0;
                }
            }
        });
        LTraceLibrary::Clear();
        return Total / static_cast<double>(Steps);
    }

    /** True when the body of Entity sleeps */
    [[nodiscard]] bool IsAsleep(FEntity Entity) const
    {
        FDebugBodies Found;
        Physics.AddDebugBodies(Found);
        return Found.Bodies.ContainsByPredicate([Entity](const FDebugBody& Body)
        {
            return Body.Entity == Entity && !Body.bAwake;
        });
    }

    /** Where Entity is on the 2D plane, in centimeters */
    [[nodiscard]] static FVector2 GetPosition(FEntity Entity)
    {
        return FScenePlane().ToPlane(Entity.GetComponent<CTransformComponent>().Local.Location);
    }

public: // Variables
    /** The session the physics finds the jobs in */
    MSession Session;

    /** The world */
    TUniquePtr<MWorld> World;

    /** Its physics */
    SPhysics2DSubsystem& Physics;
};

TEST_CASE("A dynamic body falls with the scene's gravity, in centimeters, and rests on a static box")
{
    const FPhysicsTest Test(FVector2(0.0f, -980.0f));
    // A floor turned to face right, so its length lies along the 2D x axis
    const FEntity Floor = Test.Make("Floor", FVector2(0.0f, 0.0f));
    Floor.EditComponent<CTransformComponent>().Local.Rotation = FScenePlane().FromPlaneAngle(0.0f);
    Floor.AddComponent(FPhysicsTest::MakeBoxCollider(FVector2(2000.0f, 100.0f)));
    const FEntity Ball = Test.Make("Ball", FVector2(0.0f, 500.0f));
    Ball.AddComponent<CBody2DComponent>();
    Ball.AddComponent<CCollider2DComponent>().Radius = 50.0f;

    // Half a second of free fall: y = 500 - 980 * 0.5^2 / 2, within the error of stepping
    Test.Step(30);
    CHECK(FPhysicsTest::GetPosition(Ball).Y == doctest::Approx(500.0f - 122.5f).epsilon(0.02));
    CHECK(Ball.GetComponent<CBody2DComponent>().Velocity.Y == doctest::Approx(-490.0f).epsilon(0.02));

    // Then it rests on the floor: its center one radius above the floor's top
    Test.Step(180);
    CHECK(FPhysicsTest::GetPosition(Ball).Y == doctest::Approx(100.0f).epsilon(0.02));
    CHECK(LMathLibrary::Abs(FPhysicsTest::GetPosition(Ball).X) < 0.01f);
    CHECK(Test.Physics.IsTouching(Ball, Floor));
    CHECK(FPhysicsTest::GetPosition(Floor) == FVector2(0.0f, 0.0f));
}

TEST_CASE("A kinematic body moves at its velocity, and a transform that gameplay sets moves a body at once")
{
    const FPhysicsTest Test;
    const FEntity Platform = Test.Make("Platform", FVector2(0.0f, 0.0f));
    CBody2DComponent Moving;
    Moving.Type = EBody2DType::Kinematic;
    Moving.Velocity = FVector2(100.0f, 0.0f);
    Moving.AngularVelocity = 90.0f;
    Platform.AddComponent(Moving);
    Test.Step(60);
    CHECK(FPhysicsTest::GetPosition(Platform).X == doctest::Approx(100.0f).epsilon(0.001));
    // It started facing up, a quarter turn from the 2D x axis, and turned another quarter
    CHECK(FScenePlane().ToPlaneAngle(Platform.GetComponent<CTransformComponent>().Local.Rotation)
        == doctest::Approx(LMathLibrary::Pi).epsilon(0.001));

    Platform.EditComponent<CTransformComponent>().Local.Location = FScenePlane().FromPlane(FVector2(1000.0f, 0.0f));
    Platform.EditComponent<CBody2DComponent>().Velocity = FVector2(0.0f, 60.0f);
    Test.Step();
    CHECK(FPhysicsTest::GetPosition(Platform).X == doctest::Approx(1000.0f));
    CHECK(FPhysicsTest::GetPosition(Platform).Y == doctest::Approx(1.0f).epsilon(0.001));
}

TEST_CASE("A bounce keeps the restitution's share of the speed, and the contact is reported once")
{
    const FPhysicsTest Test;
    // A wall that is not turned faces up: 1000 long up the screen, 100 across
    const FEntity Wall = Test.Make("Wall", FVector2(300.0f, 0.0f));
    Wall.AddComponent(FPhysicsTest::MakeBoxCollider(FVector2(1000.0f, 100.0f)));
    const FEntity Ball = Test.Make("Ball", FVector2(0.0f, 0.0f));
    Ball.AddComponent<CBody2DComponent>().Velocity = FVector2(600.0f, 0.0f);
    CCollider2DComponent Bouncy;
    Bouncy.Radius = 25.0f;
    Bouncy.Friction = 0.0f;
    Bouncy.Restitution = 0.5f;
    Ball.AddComponent(Bouncy);

    int32 Reported = 0;
    for (int32 Step = 0; Step < 60; ++Step)
    {
        Test.Step();
        for (const FContact2D& Contact : Test.Physics.GetContacts())
        {
            const bool bPair = (Contact.A == Ball && Contact.B == Wall) || (Contact.A == Wall && Contact.B == Ball);
            Reported += bPair ? 1 : 0;

            // Where they touch: the wall's face, 50 cm before its center
            CHECK(Contact.Point.X == doctest::Approx(250.0f).epsilon(0.02));
            CHECK(LMathLibrary::Abs(Contact.Normal.X) == doctest::Approx(1.0f).epsilon(0.01));
        }
    }
    CHECK(Reported == 1);
    CHECK(Ball.GetComponent<CBody2DComponent>().Velocity.X == doctest::Approx(-300.0f).epsilon(0.05));
    CHECK(FPhysicsTest::GetPosition(Ball).X < 250.0f);
}

TEST_CASE("A sensor notices a body that goes through it, and touches nothing")
{
    const FPhysicsTest Test;
    const FEntity Zone = Test.Make("Zone", FVector2(200.0f, 0.0f));
    Zone.AddComponent(FPhysicsTest::MakeSensorCollider(60.0f));
    const FEntity Ship = Test.Make("Ship", FVector2(0.0f, 0.0f));
    Ship.AddComponent<CBody2DComponent>().Velocity = FVector2(600.0f, 0.0f);
    Ship.AddComponent<CCollider2DComponent>().Radius = 20.0f;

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
    CHECK(Ship.GetComponent<CBody2DComponent>().Velocity.X == doctest::Approx(600.0f));
}

// A behavior that counts what goes into its entity's sensor, and what leaves
class BPhysicsTestGateBehavior final : public BBehavior
{
public: // Functions
    void OnSetup() override
    {
        FBody2DEvents& Events = GetEntity().FindOrAddComponent<FBody2DEvents>();
        Events.OnTouchBegin.Add(this, &BPhysicsTestGateBehavior::OnEntered);
        Events.OnTouchEnd.Add(this, &BPhysicsTestGateBehavior::OnLeft);
    }

    void OnEntered(const FTouch2D& Touch)
    {
        ++Entered;
        Visitor = Touch.Other;
        Normal = Touch.Normal;
    }

    void OnLeft(FEntity Other) { Left += Other == Visitor ? 1 : 0; }

public: // Variables
    /** How many times a body went in */
    int32 Entered = 0;

    /** How many times the last visitor left */
    int32 Left = 0;

    /** The last body that went in */
    FEntity Visitor;

    /** The direction from the sensor to the last visitor */
    FVector2 Normal;
};

TEST_CASE("Behaviors hear their entity's touches after the physics step, and a removed behavior hears nothing")
{
    const FPhysicsTest Test;
    const FEntity Zone = Test.Make("Zone", FVector2(200.0f, 0.0f));
    Zone.AddComponent(FPhysicsTest::MakeSensorCollider(60.0f));
    const FEntity Ship = Test.Make("Ship", FVector2(0.0f, 0.0f));
    Ship.AddComponent<CBody2DComponent>().Velocity = FVector2(600.0f, 0.0f);
    Ship.AddComponent<CCollider2DComponent>().Radius = 20.0f;
    BPhysicsTestGateBehavior& Gate = Zone.AddBehavior<BPhysicsTestGateBehavior>();
    BPhysicsTestGateBehavior& Gone = Ship.AddBehavior<BPhysicsTestGateBehavior>();
    Test.Step();
    Ship.RemoveBehavior(Gone);

    Test.Step(60);
    CHECK(Gate.Entered == 1);
    CHECK(Gate.Visitor == Ship);
    CHECK(Gate.Normal.X < -0.9f);
    CHECK(Gate.Left == 1);
    CHECK(Ship.GetComponent<FBody2DEvents>().OnTouchBegin.IsEmpty());
}

TEST_CASE(
    "A body switched off in a sensor leaves it, and one whose shape is made again inside stays without new events")
{
    const FPhysicsTest Test;
    const FEntity Zone = Test.Make("Zone", FVector2(0.0f, 0.0f));
    Zone.AddComponent(FPhysicsTest::MakeSensorCollider(100.0f));
    const FEntity Ball = Test.Make("Ball", FVector2(0.0f, 0.0f));
    Ball.AddComponent<CBody2DComponent>();
    Ball.AddComponent<CCollider2DComponent>().Radius = 20.0f;
    BPhysicsTestGateBehavior& Gate = Zone.AddBehavior<BPhysicsTestGateBehavior>();
    Test.Step(2);
    CHECK(Gate.Entered == 1);

    // Switched off, it leaves; switched on, it comes in again
    Ball.SetActive(false);
    Test.Step(2);
    CHECK(Gate.Left == 1);
    CHECK_FALSE(Test.Physics.IsTouching(Zone, Ball));
    Ball.SetActive(true);
    Test.Step(2);
    CHECK(Gate.Entered == 2);

    // A new radius makes its body again, still inside: nothing begins or ends
    Ball.EditComponent<CCollider2DComponent>().Radius = 30.0f;
    Test.Step(2);
    CHECK(Gate.Entered == 2);
    CHECK(Gate.Left == 1);
    CHECK(Test.Physics.IsTouching(Zone, Ball));

    // Without a collider it is in nothing any more
    Ball.RemoveComponent<CCollider2DComponent>();
    Test.Step(2);
    CHECK(Gate.Left == 2);

    // Destroyed inside, it is gone from what the sensor touches
    Ball.AddComponent<CCollider2DComponent>().Radius = 20.0f;
    Test.Step(2);
    CHECK(Test.Physics.GetTouching(Zone) == TArray<FEntity>{Ball});
    Ball.Destroy();
    Test.Step(2);
    CHECK(Test.Physics.GetTouching(Zone).IsEmpty());
    CHECK(Gate.Left == 2);
}

TEST_CASE("A body hears that it stopped touching another one that was switched off")
{
    const FPhysicsTest Test(FVector2(0.0f, -980.0f));
    const FEntity Floor = Test.Make("Floor", FVector2(0.0f, -200.0f));
    Floor.AddComponent(FPhysicsTest::MakeBoxCollider(FVector2(400.0f, 400.0f)));
    const FEntity Ball = Test.Make("Ball", FVector2(0.0f, 50.0f));
    Ball.AddComponent<CBody2DComponent>();
    Ball.AddComponent<CCollider2DComponent>().Radius = 50.0f;
    BPhysicsTestGateBehavior& Bumper = Ball.AddBehavior<BPhysicsTestGateBehavior>();
    Test.Step(60);
    CHECK(Bumper.Entered == 1);
    CHECK(Bumper.Visitor == Floor);
    CHECK(Bumper.Left == 0);

    Floor.SetActive(false);
    Test.Step(2);
    CHECK(Bumper.Left == 1);
    CHECK(Test.Physics.GetTouching(Ball).IsEmpty());
}

TEST_CASE("Bodies follow their entities: switched off, destroyed or changed")
{
    const FPhysicsTest Test;
    const FEntity Rock = Test.Make("Rock", FVector2(0.0f, 0.0f));
    Rock.AddComponent<CCollider2DComponent>();
    const FEntity Ship = Test.Make("Ship", FVector2(500.0f, 0.0f));
    Ship.AddComponent<CBody2DComponent>().Velocity = FVector2(10.0f, 0.0f);
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 2);

    // A changed collider makes the body again, where the entity is now
    Ship.AddComponent<CCollider2DComponent>().Radius = 30.0f;
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 2);
    CHECK(Ship.GetComponent<CBody2DComponent>().Velocity.X == doctest::Approx(10.0f));

    Rock.SetActive(false);
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 1);
    Rock.SetActive(true);
    Ship.Destroy();
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 1);

    // A body removed from the middle leaves the others as they were: the last one takes its place
    const FEntity Probe = Test.Make("Probe", FVector2(0.0f, 500.0f));
    Probe.AddComponent<CBody2DComponent>().Velocity = FVector2(0.0f, 60.0f);
    Test.Step();
    Rock.Destroy();
    Test.Step(60);
    CHECK(Test.Physics.GetBodyCount() == 1);
    CHECK(FPhysicsTest::GetPosition(Probe).Y == doctest::Approx(500.0f + 61.0f));
    Probe.EditComponent<CBody2DComponent>().Velocity = {};
    Test.Step();
    CHECK(FPhysicsTest::GetPosition(Probe).Y == doctest::Approx(500.0f + 61.0f));
}

TEST_CASE(
    "A body under a parent that gameplay moves before the physics is taken where the parent put it, in the same step")
{
    const FPhysicsTest Test;
    const FEntity Cart = Test.Make("Cart", FVector2(0.0f, 0.0f));
    const FEntity Crate = Test.Make("Crate", FVector2(0.0f, 100.0f));
    REQUIRE(Crate.SetParent(Cart));
    Crate.AddComponent<CBody2DComponent>().Type = EBody2DType::Kinematic;
    Crate.AddComponent<CCollider2DComponent>().Radius = 20.0f;
    Test.Step();
    CHECK(Test.Physics.GetTakenCount() == 1);

    // Only the moved child is taken, and its body ends the step where the parent put it
    Test.Step();
    CHECK(Test.Physics.GetTakenCount() == 0);
    Cart.EditComponent<CTransformComponent>().Local.Location = FScenePlane().FromPlane(FVector2(300.0f, 0.0f));
    Test.Step();
    CHECK(Test.Physics.GetTakenCount() == 1);
    CHECK(FScenePlane().ToPlane(Crate.ComputeWorldTransform().Location) == FVector2(300.0f, 100.0f));
    CHECK(FPhysicsTest::GetPosition(Crate) == FVector2(0.0f, 100.0f));
}

TEST_CASE("The same scene, changed the same way, gives the same result to the bit")
{
    const auto Run = []()
    {
        FPhysicsTest Test(FVector2(0.0f, -980.0f));
        const FEntity Floor = Test.Make("Floor", FVector2(0.0f, -500.0f));
        Floor.EditComponent<CTransformComponent>().Local.Rotation = FScenePlane().FromPlaneAngle(0.0f);
        Floor.AddComponent(FPhysicsTest::MakeBoxCollider(FVector2(4000.0f, 100.0f)));
        const FEntity Paddle = Test.Make("Paddle", FVector2(-400.0f, -400.0f));
        Paddle.AddComponent<CBody2DComponent>().Type = EBody2DType::Kinematic;
        Paddle.AddComponent(FPhysicsTest::MakeBoxCollider(FVector2(40.0f, 80.0f)));
        TArray<FEntity> Balls;
        for (int32 Index = 0; Index < 60; ++Index)
        {
            const FEntity Ball = Test.Make("Ball",
                FVector2(static_cast<float>(Index % 10) * 60.0f - 300.0f, static_cast<float>(Index / 10) * 60.0f - 300.0f));
            Ball.AddComponent<CBody2DComponent>();
            Ball.AddComponent<CCollider2DComponent>().Radius = 25.0f;
            Balls.Add(Ball);
        }
        for (int32 Step = 0; Step < 180; ++Step)
        {
            Paddle.EditComponent<CTransformComponent>().Local.Location += FScenePlane().FromPlane(FVector2(3.0f, 0.0f));
            if (Step == 30)
            {
                Balls[3].EditComponent<CBody2DComponent>().LinearDamping = 2.0f;
                Balls[4].EditComponent<CCollider2DComponent>().Radius = 20.0f;
                Balls[5].SetActive(false);
                Balls[7].Destroy();
            }
            if (Step == 60)
            {
                Balls[5].SetActive(true);
                Balls[6].EditComponent<CBody2DComponent>().Type = EBody2DType::Kinematic;
            }
            Test.Step();
        }
        TArray<FVector2> Positions;
        for (const FEntity Ball : Balls)
        {
            Positions.Add(Ball.IsValid() ? FPhysicsTest::GetPosition(Ball) : FVector2());
        }
        return Positions;
    };
    const TArray<FVector2> First = Run();
    const TArray<FVector2> Second = Run();
    REQUIRE(First.Num() == Second.Num());
    int32 Different = 0;
    for (int32 Index = 0; Index < First.Num(); ++Index)
    {
        Different += First[Index].X == Second[Index].X && First[Index].Y == Second[Index].Y ? 0 : 1;
    }
    CHECK(Different == 0);
}

TEST_CASE(
    "Benchmark: 20,000 static boxes and 300 falling balls; the take costs what changed, and nothing once all rests")
{
    // Fewer in Debug, whose checks make each entity far slower
    const int32 Statics = ENGINE_BUILD_DEBUG ? 2000 : 20000;
    const FPhysicsTest Test(FVector2(0.0f, -980.0f));
    const FEntity Floor = Test.Make("Floor", FVector2(0.0f, -100.0f));
    Floor.EditComponent<CTransformComponent>().Local.Rotation = FScenePlane().FromPlaneAngle(0.0f);
    Floor.AddComponent(FPhysicsTest::MakeBoxCollider(FVector2(40000.0f, 100.0f)));
    for (int32 Index = 0; Index < Statics; ++Index)
    {
        const FEntity Box = Test.Make("Box",
            FVector2(static_cast<float>(Index % 200) * 200.0f - 20000.0f, -1000.0f - static_cast<float>(Index / 200) * 200.0f));
        Box.AddComponent(FPhysicsTest::MakeBoxCollider(FVector2(100.0f, 100.0f)));
    }
    for (int32 Index = 0; Index < 300; ++Index)
    {
        const FEntity Ball = Test.Make("Ball", FVector2(static_cast<float>(Index) * 120.0f - 18000.0f, 100.0f));
        Ball.AddComponent<CBody2DComponent>();
        Ball.AddComponent<CCollider2DComponent>().Radius = 25.0f;
    }
    const uint64 Start = LTraceLibrary::Now();
    Test.Step();
    const double FirstStep = static_cast<double>(LTraceLibrary::Now() - Start) / 1000000.0;
    CHECK(Test.Physics.GetBodyCount() == Statics + 301);

    const double Falling = Test.MeasureZone("Physics2D.Take", 20);
    Test.Step(400);
    const double Resting = Test.MeasureZone("Physics2D.Take", 60);
    CHECK(Test.Physics.GetTakenCount() == 0);
    MESSAGE("First step " << FirstStep << " ms; take while falling " << Falling << " ms, take at rest " << Resting
                          << " ms");
}

TEST_CASE("The physics' debug categories draw colliders from their components: a sensor is a trigger, a collider "
          "without a body is static")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    SDebugDrawSubsystem& Debug = World->AddSubsystem<SDebugDrawSubsystem>(ETickGroup::PrePhysics);
    MDebugCategoryRegistry Categories;
    Categories.RegisterPhysics();
    Debug.AddCategories(Categories);
    const FEntity Wall = World->CreateEntity("Wall");
    Wall.AddComponent<CTransformComponent>();
    Wall.AddComponent<CCollider2DComponent>().Shape = ECollider2DShape::Box;
    const FEntity Zone = World->CreateEntity("Zone");
    Zone.AddComponent<CTransformComponent>();
    Zone.AddComponent<CCollider2DComponent>().bSensor = true;
    World->RefreshTransforms();
    TArray<FDebugShape> Shapes;
    LPhysics2DDebugLibrary::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.IsEmpty());
    Debug.SetShown(MDebugCategoryRegistry::Triggers, true);
    LPhysics2DDebugLibrary::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    REQUIRE(Shapes.Num() == 1);
    CHECK(Shapes[0].Type == EDebugShape::Circle);
}

TEST_CASE("The physics gives the same result, to the bit, with workers and without")
{
    // A pile of dynamic circles falling onto a static floor, enough for Box2D to split its work
    const auto Run = [](MJobSystem* Jobs)
    {
        FPhysicsTest Test(FVector2(0.0f, -980.0f), Jobs);
        const FEntity Floor = Test.Make("Floor", FVector2(0.0f, -500.0f));
        Floor.AddComponent(FPhysicsTest::MakeBoxCollider(FVector2(20000.0f, 100.0f)));
        TArray<FEntity> Balls;
        for (int32 Index = 0; Index < SPhysics2DSubsystem::WorkToSplit; ++Index)
        {
            const FEntity Ball = Test.Make(
                "Ball", FVector2(static_cast<float>(Index % 200) * 60.0f - 6000.0f, static_cast<float>(Index / 200) * 60.0f));
            Ball.AddComponent<CBody2DComponent>().Type = EBody2DType::Dynamic;
            Ball.AddComponent<CCollider2DComponent>().Radius = 25.0f;
            Balls.Add(Ball);
        }
        Test.Step(45);
        TArray<FVector2> Positions;
        for (const FEntity Ball : Balls)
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
    const FPhysicsTest Test(FVector2(0.0f, -980.0f));
    const FEntity Floor = Test.Make("Floor", FVector2(0.0f, 0.0f));
    Floor.EditComponent<CTransformComponent>().Local.Rotation = FScenePlane().FromPlaneAngle(0.0f);
    Floor.AddComponent(FPhysicsTest::MakeBoxCollider(FVector2(2000.0f, 100.0f)));
    const FEntity Holder = Test.Make("Holder", FVector2(300.0f, 500.0f));
    const FEntity Ball = Test.Make("Ball", FVector2(0.0f, 0.0f));
    REQUIRE(Ball.SetParent(Holder));
    Ball.AddComponent<CBody2DComponent>();
    Ball.AddComponent<CCollider2DComponent>().Radius = 50.0f;

    // It rests on the floor in the world: one radius above the floor's top, under the holder
    Test.Step(240);
    CHECK(FScenePlane().ToPlane(Ball.ComputeWorldTransform().Location).Y == doctest::Approx(100.0f).epsilon(0.02));
    CHECK(FPhysicsTest::GetPosition(Ball).Y == doctest::Approx(-400.0f).epsilon(0.02));
    CHECK(LMathLibrary::Abs(FPhysicsTest::GetPosition(Ball).X) < 0.01f);
    CHECK(Test.Physics.IsTouching(Ball, Floor));
}

TEST_CASE("A body at rest is told of no more, and still follows gameplay and a parent that moves")
{
    const FPhysicsTest Test(FVector2(0.0f, 0.0f));
    const FEntity Holder = Test.Make("Holder", FVector2(300.0f, 0.0f));
    const FEntity Child = Test.Make("Child", FVector2(0.0f, 500.0f));
    REQUIRE(Child.SetParent(Holder));
    const FEntity Alone = Test.Make("Alone", FVector2(0.0f, 0.0f));
    for (const FEntity Entity : {Child, Alone})
    {
        Entity.AddComponent<CBody2DComponent>();
        Entity.AddComponent<CCollider2DComponent>().Radius = 50.0f;
    }
    Test.Step(120);
    FDebugBodies Bodies;
    Test.Physics.AddDebugBodies(Bodies);
    REQUIRE(Bodies.Bodies.Num() == 2);
    CHECK_FALSE(Bodies.Bodies[0].bAwake);
    CHECK_FALSE(Bodies.Bodies[1].bAwake);

    // Set somewhere else while asleep: the body is there, on the plane
    FTransform& Local = Alone.EditComponent<CTransformComponent>().Local;
    Local.Location = FScenePlane().FromPlane(FVector2(700.0f, 80.0f));
    Holder.EditComponent<CTransformComponent>().Local.Location = FScenePlane().FromPlane(FVector2(900.0f, 0.0f));
    Test.Step(2);
    CHECK(FPhysicsTest::GetPosition(Alone).Equals(FVector2(700.0f, 80.0f), 0.01f));
    CHECK(FScenePlane().ToPlane(Child.ComputeWorldTransform().Location).Equals(FVector2(900.0f, 500.0f), 0.01f));

    // Pushed: it wakes, and its entity moves with it
    Alone.EditComponent<CBody2DComponent>().Velocity = FVector2(60.0f, 0.0f);
    Test.Step(60);
    CHECK(FPhysicsTest::GetPosition(Alone).X == doctest::Approx(760.0f).epsilon(0.01));
}

TEST_CASE("A body at rest that gameplay sets in the air falls from there, and stops touching its floor")
{
    const FPhysicsTest Test(FVector2(0.0f, -980.0f));
    const FEntity Floor = Test.MakeFloor();
    const FEntity Ball = Test.Make("Ball", FVector2(0.0f, 50.0f));
    Ball.AddComponent<CBody2DComponent>();
    Ball.AddComponent<CCollider2DComponent>().Radius = 50.0f;
    Test.Step(120);
    REQUIRE(Test.IsAsleep(Ball));
    REQUIRE(Test.Physics.IsTouching(Ball, Floor));

    // Half a second of free fall is 122.5 cm
    Ball.EditComponent<CTransformComponent>().Local.Location = FScenePlane().FromPlane(FVector2(0.0f, 550.0f));
    Test.Step(30);
    CHECK(FPhysicsTest::GetPosition(Ball).Y == doctest::Approx(550.0f - 122.5f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.IsTouching(Ball, Floor));
}

TEST_CASE("What rests on a floor without a body falls when the floor moves away")
{
    const FPhysicsTest Test(FVector2(0.0f, -980.0f));
    const FEntity Trapdoor = Test.MakeFloor();
    const FEntity Ball = Test.Make("Ball", FVector2(0.0f, 50.0f));
    Ball.AddComponent<CBody2DComponent>();
    Ball.AddComponent<CCollider2DComponent>().Radius = 50.0f;
    Test.Step(120);
    REQUIRE(Test.IsAsleep(Ball));
    REQUIRE(Test.Physics.IsTouching(Ball, Trapdoor));

    // Half a second of free fall is 122.5 cm
    Trapdoor.EditComponent<CTransformComponent>().Local.Location = FScenePlane().FromPlane(FVector2(5000.0f, -50.0f));
    Test.Step(30);
    CHECK(FPhysicsTest::GetPosition(Ball).Y == doctest::Approx(50.0f - 122.5f).epsilon(0.05));
    CHECK_FALSE(Test.Physics.IsTouching(Ball, Trapdoor));
}

TEST_CASE("A wall without a body that is set into a body at rest pushes it out, and a sensor lets it sleep")
{
    const FPhysicsTest Test(FVector2(0.0f, -980.0f));
    const FEntity Floor = Test.MakeFloor();
    const FEntity Crate = Test.Make("Crate", FVector2(0.0f, 50.0f));
    const FEntity Wall = Test.Make("Wall", FVector2(500.0f, 50.0f));
    Crate.AddComponent<CBody2DComponent>();
    for (const FEntity Entity : {Crate, Wall})
    {
        Entity.EditComponent<CTransformComponent>().Local.Rotation = FScenePlane().FromPlaneAngle(0.0f);
        Entity.AddComponent(FPhysicsTest::MakeBoxCollider(FVector2(100.0f, 100.0f)));
    }
    Test.Step(120);
    REQUIRE(Test.IsAsleep(Crate));
    REQUIRE(Test.Physics.IsTouching(Crate, Floor));

    // A sensor notices the crate without a touch
    const FEntity Sensor = Test.Make("Sensor", FVector2(-500.0f, 50.0f));
    Sensor.AddComponent(FPhysicsTest::MakeSensorCollider(50.0f));
    Test.Step(1);
    Sensor.EditComponent<CTransformComponent>().Local.Location = FScenePlane().FromPlane(FVector2(0.0f, 50.0f));
    Test.Step(1);
    CHECK(Test.Physics.IsTouching(Sensor, Crate));
    CHECK(Test.IsAsleep(Crate));

    // The wall reaches 20 cm into the crate
    Wall.EditComponent<CTransformComponent>().Local.Location = FScenePlane().FromPlane(FVector2(80.0f, 50.0f));
    Test.Step(60);
    CHECK(FPhysicsTest::GetPosition(Crate).X == doctest::Approx(-20.0f).epsilon(0.1));
    CHECK(Test.Physics.IsTouching(Crate, Wall));
}

TEST_CASE("A new gravity in the scene moves the bodies that sleep, but not one that no gravity pulls")
{
    const FPhysicsTest Test;
    const FEntity Ball = Test.Make("Ball", FVector2(0.0f, 500.0f));
    Ball.AddComponent<CBody2DComponent>();
    const FEntity Balloon = Test.Make("Balloon", FVector2(300.0f, 500.0f));
    Balloon.AddComponent<CBody2DComponent>().GravityScale = 0.0f;
    for (const FEntity Entity : {Ball, Balloon})
    {
        Entity.AddComponent<CCollider2DComponent>().Radius = 50.0f;
    }
    Test.Step(60);
    REQUIRE(Test.IsAsleep(Ball));

    // Half a second of free fall is 122.5 cm
    LSceneLibrary::FindSettings(*Test.World).EditComponent<FPhysics2DSettings>().Gravity = FVector2(0.0f, -980.0f);
    Test.Step(30);
    CHECK(FPhysicsTest::GetPosition(Ball).Y == doctest::Approx(500.0f - 122.5f).epsilon(0.01));
    CHECK(FPhysicsTest::GetPosition(Balloon).Y == 500.0f);
    CHECK(Test.IsAsleep(Balloon));
}

TEST_CASE("On the side plane, gravity pulls along world -Z and the depth is kept")
{
    const FPhysicsTest Test(FVector2(0.0f, -980.0f), nullptr, EScenePlane::Side);
    FScenePlane Side;
    Side.Plane = EScenePlane::Side;
    const FEntity Ball = Test.World->CreateEntity("Ball");
    Ball.AddComponent<CTransformComponent>().Local.Location = Side.FromPlane(FVector2(40.0f, 500.0f), 7.0f);
    Ball.AddComponent<CBody2DComponent>();
    Ball.AddComponent<CCollider2DComponent>().Radius = 50.0f;

    // Half a second of free fall, along world Z
    Test.Step(30);
    const FVector Location = Ball.GetComponent<CTransformComponent>().Local.Location;
    CHECK(Location.Z == doctest::Approx(500.0f - 122.5f).epsilon(0.02));
    CHECK(Location.Y == doctest::Approx(40.0f));
    CHECK(Location.X == 7.0f);
}

TEST_CASE("Tools list each 2D body with if it is awake, each touch once, and what a sensor holds")
{
    const FPhysicsTest Test;
    const FEntity Wall = Test.Make("Wall", FVector2(200.0f, 0.0f));
    Wall.AddComponent(FPhysicsTest::MakeBoxCollider(FVector2(100.0f, 100.0f)));
    const FEntity Crate = Test.Make("Crate", FVector2(95.0f, 0.0f));
    Crate.AddComponent<CBody2DComponent>().Velocity = FVector2(60.0f, 0.0f);
    Crate.AddComponent(FPhysicsTest::MakeBoxCollider(FVector2(100.0f, 100.0f)));
    const FEntity Zone = Test.Make("Zone", FVector2(60.0f, 0.0f));
    Zone.AddComponent(FPhysicsTest::MakeSensorCollider(40.0f));
    Test.Step(10);
    FDebugBodies Found;
    Test.Physics.AddDebugBodies(Found);
    REQUIRE(Found.Bodies.Num() == 3);
    for (const FDebugBody& Body : Found.Bodies)
    {
        CHECK_FALSE(Body.b3D);
        CHECK(Body.bAwake == (Body.Entity == Crate));
    }
    REQUIRE(Found.Contacts.Num() == 2);
    for (const FDebugContact& Contact : Found.Contacts)
    {
        // The sensor is first; the two that bump are in either order
        CHECK(Contact.A == (Contact.bSensor ? Zone : (Contact.B == Wall ? Crate : Wall)));
        CHECK((Contact.B == Crate || !Contact.bSensor));
    }
    CHECK(Found.Contacts[0].bSensor != Found.Contacts[1].bSensor);
}
