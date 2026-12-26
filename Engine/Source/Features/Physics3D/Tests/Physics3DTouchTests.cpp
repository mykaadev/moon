#include "MPhysics3DTest.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Types/FBody3DEvents.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Types/FDebugBodies.h"

TEST_CASE("A body of several shapes begins and stops touching once, however many of its shapes touch")
{
    // Two boxes and a ball, all resting on the ground at once
    FMeshData Mesh = MPhysics3DTest::MakeBoxes({FVector(0.0f, 0.0f, 0.0f)}, 50.0f);
    MPhysics3DTest::AddNode(Mesh, "COL_Box_Ahead", FVector(200.0f, 0.0f, 0.0f));
    MPhysics3DTest::AddNode(Mesh, "COL_Sphere_Behind", FVector(-200.0f, 0.0f, 0.0f));
    MPhysics3DTest::AddPiece(Mesh, EMeshCollisionShape::Box, MPhysics3DTest::MakeCorners(50.0f));
    MPhysics3DTest::AddPiece(Mesh, EMeshCollisionShape::Box, MPhysics3DTest::MakeCorners(50.0f), 0);
    MPhysics3DTest::AddPiece(Mesh, EMeshCollisionShape::Sphere, MPhysics3DTest::MakeBall(50.0f, 0.0f), 1);
    const FAssetId Cart = FAssetId::New();
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    Test.Loader->AddMeshData(Cart, MoveTemp(Mesh));
    const FEntity Ground = Test.MakeGround();
    const FEntity Body = Test.Make("Cart", FVector(0.0f, 0.0f, 100.0f));
    Body.AddComponent<CBody3DComponent>();
    Body.AddComponent(MPhysics3DTest::MakeMeshCollider(Cart));
    BPhysics3DTestGateBehavior& Bumper = Body.AddBehavior<BPhysics3DTestGateBehavior>();
    Test.Step(60);
    CHECK(Test.Physics.GetShapeCount(Body) == 3);
    CHECK(Test.Physics.IsTouching(Body, Ground));
    CHECK(Bumper.Entered == 1);
    CHECK(Bumper.Visitor == Ground);
    CHECK(Test.Physics.GetTouching(Ground) == TArray<FEntity>{Body});

    // Lifted off the ground while asleep, it wakes, falls and stops touching once
    CTransformComponent& Transform = Body.EditComponent<CTransformComponent>();
    Transform.Local.Location.Z = 1000.0f;
    Transform.bTeleport = true;
    Test.Step(2);
    CHECK(MPhysics3DTest::GetLocation(Body).Z < 1000.0f);
    CHECK_FALSE(Test.Physics.IsTouching(Body, Ground));
    CHECK(Bumper.Left == 1);
}

TEST_CASE("Behaviors hear touches begin and end: two bodies, and a body that goes through a sensor")
{
    const MPhysics3DTest Test;
    const FEntity Zone = Test.Make("Zone", FVector(200.0f, 0.0f, 0.0f));
    Zone.AddComponent(MPhysics3DTest::MakeSensorCollider(60.0f));
    const FEntity Rover = Test.Make("Rover", FVector(0.0f, 0.0f, 0.0f));
    Rover.AddComponent<CBody3DComponent>().Velocity = FVector(600.0f, 0.0f, 0.0f);
    Rover.AddComponent<CCollider3DComponent>().Radius = 20.0f;
    const FEntity Wall = Test.Make("Wall", FVector(800.0f, 0.0f, 0.0f));
    Wall.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 1000.0f, 1000.0f)));
    BPhysics3DTestGateBehavior& Gate = Zone.AddBehavior<BPhysics3DTestGateBehavior>();
    BPhysics3DTestGateBehavior& Bumper = Rover.AddBehavior<BPhysics3DTestGateBehavior>();

    bool bInside = false;
    for (int32 Step = 0; Step < 90; ++Step)
    {
        Test.Step();
        bInside = bInside || Test.Physics.IsTouching(Zone, Rover);
    }
    CHECK(bInside);
    CHECK(Gate.Entered == 1);
    CHECK(Gate.Visitor == Rover);
    CHECK(Gate.Normal.X < -0.5f);
    CHECK(Gate.Left == 1);

    // The rover went into the sensor, then hit the wall; it touches nothing in the sensor
    CHECK(Bumper.Entered == 2);
    CHECK(Bumper.Visitor == Wall);
    CHECK(Bumper.Normal.X == doctest::Approx(1.0f).epsilon(0.01));
    CHECK(Test.Physics.IsTouching(Rover, Wall));
    CHECK(Test.Physics.GetTouching(Wall) == TArray<FEntity>{Rover});

    // Pushed back off the wall, the touch ends: the rover has now left the sensor and the wall
    Rover.EditComponent<CBody3DComponent>().Velocity = FVector(-600.0f, 0.0f, 0.0f);
    Test.Step(10);
    CHECK_FALSE(Test.Physics.IsTouching(Rover, Wall));
    CHECK(Bumper.Left == 2);
}

TEST_CASE(
    "A body switched off in a sensor leaves it, and one whose shape is made again inside stays without new events")
{
    const MPhysics3DTest Test;
    const FEntity Zone = Test.Make("Zone", {});
    Zone.AddComponent(MPhysics3DTest::MakeSensorCollider(100.0f));
    const FEntity Ball = Test.Make("Ball", {});
    Ball.AddComponent<CBody3DComponent>();
    Ball.AddComponent<CCollider3DComponent>().Radius = 20.0f;
    BPhysics3DTestGateBehavior& Gate = Zone.AddBehavior<BPhysics3DTestGateBehavior>();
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

    // A new radius makes its shape again, still inside: nothing begins or ends
    Ball.EditComponent<CCollider3DComponent>().Radius = 30.0f;
    Test.Step(2);
    CHECK(Gate.Entered == 2);
    CHECK(Gate.Left == 1);
    CHECK(Test.Physics.IsTouching(Zone, Ball));
}

TEST_CASE("Ray and sphere casts hit the first collider, and overlaps find colliders; both leave out sensors")
{
    const MPhysics3DTest Test;
    const FEntity Ground = Test.MakeGround();
    const FEntity Ball = Test.Make("Ball", FVector(0.0f, 0.0f, 100.0f));
    Ball.AddComponent<CCollider3DComponent>().Radius = 50.0f;
    const FEntity Zone = Test.Make("Zone", FVector(0.0f, 0.0f, 500.0f));
    Zone.AddComponent(MPhysics3DTest::MakeSensorCollider(50.0f));
    Test.Step();

    const TOptional<FHit3D> Hit = Test.Physics.CastRay(FVector(0.0f, 0.0f, 1000.0f), FVector(0.0f, 0.0f, -1000.0f));
    REQUIRE(Hit.IsSet());
    CHECK(Hit->Entity == Ball);
    CHECK(Hit->Point.Z == doctest::Approx(150.0f).epsilon(0.001));
    CHECK(Hit->Normal.Z == doctest::Approx(1.0f).epsilon(0.001));
    CHECK(Hit->Distance == doctest::Approx(850.0f).epsilon(0.001));

    const TOptional<FHit3D> Past = Test.Physics.CastRay(FVector(0.0f, 0.0f, 1000.0f), FVector(0.0f, 0.0f, -1000.0f), Ball);
    REQUIRE(Past.IsSet());
    CHECK(Past->Entity == Ground);
    CHECK(Past->Point.Z == doctest::Approx(0.0f).epsilon(0.001));
    CHECK_FALSE(Test.Physics.CastRay(FVector(0.0f, 0.0f, 1000.0f), FVector(0.0f, 0.0f, 600.0f)).IsSet());

    const TOptional<FHit3D> Swept = Test.Physics.CastSphere(FVector(0.0f, 0.0f, 1000.0f), FVector(0.0f, 0.0f, -1000.0f), 20.0f);
    REQUIRE(Swept.IsSet());
    CHECK(Swept->Entity == Ball);
    CHECK(Swept->Distance == doctest::Approx(830.0f).epsilon(0.001));

    CHECK(Test.Physics.OverlapSphere(FVector(0.0f, 0.0f, 100.0f), 10.0f) == TArray<FEntity>{Ball});
    CHECK(Test.Physics.OverlapSphere(FVector(0.0f, 0.0f, 500.0f), 10.0f).IsEmpty());
    CHECK(Test.Physics.OverlapBox(FVector(500.0f, 0.0f, 0.0f), FVector(100.0f, 100.0f, 100.0f), FQuat::Identity())
        == TArray<FEntity>{Ground});
}

TEST_CASE("Casts and overlaps meet only the layers they ask for, and a layer changed in place moves its shapes")
{
    const MPhysics3DTest Test;
    const FEntity Ground = Test.MakeGround();
    const FEntity Rover = Test.Make("Rover", FVector(0.0f, 0.0f, 100.0f));
    CCollider3DComponent Collider;
    Collider.Radius = 50.0f;
    Collider.Layer = "Vehicle";
    Rover.AddComponent(Collider);
    Test.Step();
    CHECK(Test.Physics.GetLayerMask("Default") == 1);
    CHECK(Test.Physics.GetLayerMask("Vehicle") == 2);
    CHECK(Test.Physics.GetLayerMask("Debris") == 0);

    // Every layer meets the rover first; leaving Vehicle out meets the ground under it
    const uint64 Solid = SPhysics3DSubsystem::AllLayers & ~Test.Physics.GetLayerMask("Vehicle");
    const TOptional<FHit3D> Hit = Test.Physics.CastRay(FVector(0.0f, 0.0f, 1000.0f), FVector(0.0f, 0.0f, -1000.0f));
    REQUIRE(Hit.IsSet());
    CHECK(Hit->Entity == Rover);
    const TOptional<FHit3D> Past =
        Test.Physics.CastSphere(FVector(0.0f, 0.0f, 1000.0f), FVector(0.0f, 0.0f, -1000.0f), 20.0f, {}, Solid);
    REQUIRE(Past.IsSet());
    CHECK(Past->Entity == Ground);
    CHECK(Test.Physics.OverlapSphere(FVector(0.0f, 0.0f, 100.0f), 10.0f, Solid).IsEmpty());
    CHECK(Test.Physics.OverlapBox(
              FVector(0.0f, 0.0f, 100.0f), FVector(20.0f, 20.0f, 20.0f), FQuat::Identity(), Test.Physics.GetLayerMask("Vehicle"))
        == TArray<FEntity>{Rover});

    // Back on Default, the same body is met again
    Rover.EditComponent<CCollider3DComponent>().Layer = "Default";
    Test.Step();
    const TOptional<FHit3D> Again = Test.Physics.CastRay(FVector(0.0f, 0.0f, 1000.0f), FVector(0.0f, 0.0f, -1000.0f), {}, Solid);
    REQUIRE(Again.IsSet());
    CHECK(Again->Entity == Rover);
}

TEST_CASE("Only colliders give layers their bits: a query of a name no collider uses meets nothing, and the 65th name "
          "shares Default")
{
    const MPhysics3DTest Test;
    for (int32 Layer = 1; Layer <= SPhysics3DSubsystem::MaxLayers; ++Layer)
    {
        const FEntity Entity = Test.Make("Ball", FVector(static_cast<float>(Layer) * 200.0f, 0.0f, 0.0f));
        CCollider3DComponent Collider;
        Collider.Radius = 50.0f;
        Collider.Layer = FString::Format("Layer{}", Layer);
        Entity.AddComponent(Collider);
    }
    CHECK(Test.Physics.GetLayerMask("Ghost") == 0);
    Test.Step();
    CHECK(Test.Physics.GetLayerMask("Ghost") == 0);

    // 63 names get the bits after Default's; the one too many shares Default's
    uint64 Bits = 1;
    int32 Shared = 0;
    for (int32 Layer = 1; Layer <= SPhysics3DSubsystem::MaxLayers; ++Layer)
    {
        const uint64 Mask = Test.Physics.GetLayerMask(FString::Format("Layer{}", Layer));
        Shared += Mask == 1 ? 1 : 0;
        Bits |= Mask;
    }
    CHECK(Shared == 1);
    CHECK(Bits == SPhysics3DSubsystem::AllLayers);
}

TEST_CASE("Only bodies with Body 3D Events report touches, from the middle of where they touch; one that starts "
          "listening hears those it is in")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const FEntity Ground = Test.MakeGround();
    const FEntity Crate = Test.Make("Crate", FVector(300.0f, 0.0f, 100.0f));
    Crate.AddComponent<CBody3DComponent>();
    Crate.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 100.0f, 100.0f)));
    Crate.AddComponent<FBody3DEvents>();
    const FEntity Ball = Test.Make("Ball", FVector(-300.0f, 0.0f, 100.0f));
    Ball.AddComponent<CBody3DComponent>();
    Ball.AddComponent<CCollider3DComponent>().Radius = 50.0f;

    // The crate lands flat: its touch is at the middle of its face, not at a corner
    TOptional<FContact3D> Landed;
    for (int32 Step = 0; Step < 60 && !Landed.IsSet(); ++Step)
    {
        Test.Step();
        for (const FContact3D& Contact : Test.Physics.GetContacts())
        {
            CHECK((Contact.A == Crate || Contact.B == Crate));
            Landed = Contact;
        }
    }
    REQUIRE(Landed.IsSet());
    CHECK(LMathLibrary::Abs(Landed->Point.X - 300.0f) < 5.0f);
    CHECK(LMathLibrary::Abs(Landed->Point.Y) < 5.0f);
    CHECK(LMathLibrary::Abs(Landed->Point.Z) < 5.0f);
    Test.Step(30);
    CHECK(Test.Physics.IsTouching(Crate, Ground));
    CHECK_FALSE(Test.Physics.IsTouching(Ball, Ground));
    CHECK(Test.Physics.GetTouching(Ground) == TArray<FEntity>{Crate});

    // The ball rests on the ground already, and hears it once it listens
    Ball.AddComponent<FBody3DEvents>();
    Test.Step(2);
    CHECK(Test.Physics.IsTouching(Ball, Ground));
    CHECK(Test.Physics.GetTouching(Ground).Num() == 2);
}

TEST_CASE("Tools list each 3D body with if it is awake, each touch once, and what a sensor holds")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const FEntity Ground = Test.MakeGround();
    const FEntity Crate = Test.Make("Crate", FVector(0.0f, 0.0f, 60.0f));
    Crate.AddComponent<CBody3DComponent>();
    Crate.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 100.0f, 100.0f)));
    const FEntity Zone = Test.Make("Zone", FVector(0.0f, 0.0f, 50.0f));
    Zone.AddComponent(MPhysics3DTest::MakeSensorCollider(30.0f));
    Test.Step(30);
    FDebugBodies Found;
    Test.Physics.AddDebugBodies(Found);
    REQUIRE(Found.Bodies.Num() == 3);
    int32 Awake = 0;
    for (const FDebugBody& Body : Found.Bodies)
    {
        CHECK(Body.b3D);
        CHECK((!Body.bAwake || Body.Entity == Crate));
        Awake += Body.bAwake ? 1 : 0;
    }
    CHECK(Awake == 1);
    REQUIRE(Found.Contacts.Num() == 2);
    for (const FDebugContact& Contact : Found.Contacts)
    {
        // The sensor is first; the two that bump are in either order
        CHECK(Contact.A == (Contact.bSensor ? Zone : (Contact.B == Ground ? Crate : Ground)));
        CHECK((Contact.B == Crate || !Contact.bSensor));
    }
    CHECK(Found.Contacts[0].bSensor != Found.Contacts[1].bSensor);

    // At rest, it falls asleep and still touches the ground
    Test.Step(300);
    FDebugBodies Resting;
    Test.Physics.AddDebugBodies(Resting);
    CHECK_FALSE(Resting.Bodies.ContainsByPredicate([](const FDebugBody& Body) { return Body.bAwake; }));
    CHECK(Resting.Contacts.Num() == 2);
}
