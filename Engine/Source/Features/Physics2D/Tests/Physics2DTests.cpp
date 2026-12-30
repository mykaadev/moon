#include "Core/Jobs/Objects/MJobSystem.h"
#include "Physics2D/Components/CBody2DComponent.h"
#include "Physics2D/Components/CCollider2DComponent.h"
#include "Physics2D/Components/CJoint2DComponent.h"
#include "Physics2D/Subsystems/SPhysics2DSubsystem.h"
#include "Physics2D/Types/FBody2DEvents.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Solids/Interfaces/ISolids.h"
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
        CSceneSettingsComponent& Scene = Settings.AddComponent<CSceneSettingsComponent>();
        Scene.Plane = Plane;
        Scene.Gravity = FScenePlane(Plane).FromPlane(Gravity);
    }

    /** An entity at Position on the 2D plane, in centimeters */
    [[nodiscard]] FEntity Make(FStringView Name, FVector2 Position) const
    {
        const FEntity Entity = World->CreateEntity(Name);
        Entity.AddComponent<CTransformComponent>();
        Entity.EditComponent<CTransformComponent>().Local.Location = FScenePlane().FromPlane(Position);
        return Entity;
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

    // Water and the like ask for what lies loose, and push it: a force of twice its weight lifts it as fast as it fell
    CHECK_FALSE(Test.Physics.FindLooseBody(Floor).IsSet());
    const FLooseBody Loose = Test.Physics.FindLooseBody(Ball).GetValue();
    CHECK(Loose.bRests);
    CHECK((Loose.Max - Loose.Min).Equals(FScenePlane().FromPlane(FVector2(100.0f, 100.0f)), 0.1f));
    for (int32 Index = 0; Index < 30; ++Index)
    {
        Test.Physics.AddForceAt(Ball, FScenePlane().FromPlane(FVector2(0.0f, 2.0f * 980.0f * Loose.Mass)), Loose.Middle);
        Test.Step();
    }
    CHECK(Ball.GetComponent<CBody2DComponent>().Velocity.Y == doctest::Approx(490.0f).epsilon(0.02));

    // Lights and cloth ask for what is near them in a 2D scene: the floor, but not the ball above it
    TArray<FSolidBody> Near;
    Test.Physics.AddBodies(*Test.World, FVector(-80.0f, 500.0f, 0.0f), FVector(20.0f, 600.0f, 0.0f), Near);
    CHECK(Near.IsEmpty());
    LSceneLibrary::FindSettings(*Test.World).EditComponent<CSceneSettingsComponent>().bFlat = true;
    Test.Physics.AddBodies(*Test.World, FVector(-80.0f, 500.0f, 0.0f), FVector(20.0f, 600.0f, 0.0f), Near);
    REQUIRE(Near.Num() == 1);
    CHECK(Near[0].Entity == Floor);
    CHECK(Near[0].Now.Rotation.RotateVector(FVector(Near[0].HalfSize.X, 0.0f, 0.0f)).Equals(FVector(0.0f, 1000.0f, 0.0f), 0.1f));
}

TEST_CASE("A polygon that bends inward is solid along its outline, and what is one way stops only what comes from above")
{
    const FPhysicsTest Test(FVector2(0.0f, -980.0f));
    const auto Turn = [](FEntity Entity) { Entity.EditComponent<CTransformComponent>().Local.Rotation = FScenePlane().FromPlaneAngle(0.0f); };
    const auto Throw = [&Test](FVector2 From, float Up)
    {
        const FEntity Ball = Test.Make("Ball", From);
        Ball.AddComponent<CBody2DComponent>().Velocity.Y = Up;
        Ball.AddComponent<CCollider2DComponent>().Radius = 20.0f;
        return Ball;
    };

    // A cup: two high sides, and a floor between them that is 100 over its own bottom
    const FEntity Cup = Test.Make("Cup", FVector2(1000.0f, 0.0f));
    Turn(Cup);
    CCollider2DComponent Outline;
    Outline.Shape = ECollider2DShape::Polygon;
    Outline.Points = {FVector2(-200.0f, 0.0f), FVector2(200.0f, 0.0f), FVector2(200.0f, 300.0f), FVector2(150.0f, 300.0f), FVector2(150.0f, 100.0f), FVector2(-150.0f, 100.0f),
        FVector2(-150.0f, 300.0f), FVector2(-200.0f, 300.0f)};
    Cup.AddComponent(Outline);
    const FEntity Plank = Test.Make("Plank", FVector2(0.0f, 0.0f));
    Turn(Plank);
    CCollider2DComponent OneWay = FPhysicsTest::MakeBoxCollider(FVector2(400.0f, 20.0f));
    OneWay.bOneWay = true;
    Plank.AddComponent(OneWay);

    // From below one ball goes through the plank and comes to rest on it; another one does not get high enough
    const FEntity InCup = Throw(FVector2(1000.0f, 250.0f), 0.0f);
    const FEntity Through = Throw(FVector2(0.0f, -100.0f), 700.0f);
    const FEntity TooLow = Throw(FVector2(100.0f, -100.0f), 440.0f);
    Test.Step(180);
    CHECK(FPhysicsTest::GetPosition(InCup).Y == doctest::Approx(120.0f).epsilon(0.02));
    CHECK(FPhysicsTest::GetPosition(Through).Y == doctest::Approx(30.0f).epsilon(0.05));
    CHECK(FPhysicsTest::GetPosition(TooLow).Y < -500.0f);
    CHECK(Test.Physics.IsTouching(InCup, Cup));

    // A ray meets the outline and none of the seams inside
    const TOptional<FHit2D> Hit = Test.Physics.CastRay(FVector2(900.0f, 500.0f), FVector2(900.0f, -500.0f));
    REQUIRE(Hit.IsSet());
    CHECK(Hit->Distance == doctest::Approx(400.0f));
    CHECK_FALSE(Test.Physics.CastRay(FVector2(810.0f, 50.0f), FVector2(1190.0f, 50.0f)).IsSet());
}

TEST_CASE("A body under another body goes where the physics takes it, also when it was made first")
{
    const FPhysicsTest Test(FVector2(0.0f, 0.0f));
    const FEntity Child = Test.Make("Child", FVector2(300.0f, 0.0f));
    Child.AddComponent<CBody2DComponent>().LinearDamping = 0.0f;
    Child.AddComponent<CCollider2DComponent>().Radius = 10.0f;
    Test.Step();
    const FEntity Parent = Test.Make("Parent", FVector2(0.0f, 0.0f));
    CBody2DComponent& Settings = Parent.AddComponent<CBody2DComponent>();
    Settings.LinearDamping = 0.0f;
    Settings.Velocity = FVector2(600.0f, 0.0f);
    Parent.AddComponent<CCollider2DComponent>().Radius = 10.0f;
    REQUIRE(Child.SetParent(Parent));

    // The parent flies away under it, and nothing moves the child
    Test.Step(20);
    CHECK(FPhysicsTest::GetPosition(Parent).X == doctest::Approx(200.0f).epsilon(0.01));
    CHECK(FScenePlane().ToPlane(Child.ComputeWorldTransform().Location).X == doctest::Approx(300.0f).epsilon(0.001));
    CHECK(LMathLibrary::Abs(Child.GetComponent<CBody2DComponent>().Velocity.X) < 0.01f);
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

TEST_CASE("A joint holds a body on another or on the world, and keeps a hinge's limits when the body is made again")
{
    // A door that hangs on the world by its entity and reaches to the right, as an entity faces up in the picture
    const FPhysicsTest Test = FPhysicsTest(FVector2(0.0f, -980.0f));
    const FEntity Door = Test.Make("Door", FVector2(0.0f, 500.0f));
    Door.SetId(FEntityId::New());
    CCollider2DComponent Side = FPhysicsTest::MakeBoxCollider(FVector2(10.0f, 100.0f));
    Side.Offset = FVector2(0.0f, -50.0f);
    Door.AddComponent<CCollider2DComponent>(Side);
    Door.AddComponent<CBody2DComponent>();
    CJoint2DComponent Hinge;
    Hinge.bLimited = true;
    Hinge.LowerAngle = -30.0f;
    Door.AddComponent<CJoint2DComponent>(Hinge);

    // A body glued to the end of the door
    const FEntity Weight = Test.Make("Weight", FVector2(100.0f, 500.0f));
    Weight.AddComponent<CCollider2DComponent>(FPhysicsTest::MakeBoxCollider(FVector2(10.0f, 10.0f)));
    Weight.AddComponent<CBody2DComponent>();
    CJoint2DComponent Glue;
    Glue.Type = EJoint2DType::Fixed;
    Glue.Other = FEntityRef::To(Door);
    Weight.AddComponent<CJoint2DComponent>(Glue);

    const FScenePlane Plane = FScenePlane::Of(*Test.World);
    const auto GetAngle = [&Plane, Door]
    {
        return LMathLibrary::RadiansToDegrees(Plane.ToPlaneAngle(Door.GetComponent<CTransformComponent>().World.Rotation)) - 90.0f;
    };
    const auto GetPlace = [&Plane](FEntity Entity)
    {
        return Plane.ToPlane(Entity.GetComponent<CTransformComponent>().World.Location);
    };
    Test.Step(120);
    CHECK(GetAngle() == doctest::Approx(-30.0f).epsilon(0.05));
    CHECK((GetPlace(Door) - FVector2(0.0f, 500.0f)).Length() < 2.0f);
    CHECK((GetPlace(Weight) - FVector2(86.6f, 450.0f)).Length() < 4.0f);

    // Another weight makes the body again: the limit is still from where the door was placed
    Door.EditComponent<CBody2DComponent>().GravityScale = 2.0f;
    Test.Step(120);
    CHECK(GetAngle() == doctest::Approx(-30.0f).epsilon(0.05));

    // A motor lifts it, and without the joint it falls
    Door.EditComponent<CJoint2DComponent>().MotorSpeed = 90.0f;
    Door.EditComponent<CJoint2DComponent>().MaxMotorTorque = 20.0f;
    Test.Step(120);
    CHECK(GetAngle() == doctest::Approx(45.0f).epsilon(0.05));
    Door.RemoveComponent<CJoint2DComponent>();
    Test.Step(60);
    CHECK(GetPlace(Door).Y < 300.0f);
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
