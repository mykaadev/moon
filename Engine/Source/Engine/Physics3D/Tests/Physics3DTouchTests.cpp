#include "MPhysics3DTest.h"

TEST_CASE("A body of several shapes begins and stops touching once, however many of its shapes touch")
{
    // Two boxes and a ball, all resting on the ground at once
    FMeshData Mesh = MPhysics3DTest::MakeBoxes({{0.0f, 0.0f, 0.0f}}, 50.0f);
    Mesh.Nodes.Add(
        {.Name = "COL_Box_Ahead", .Transform = {.Location = {200.0f, 0.0f, 0.0f}, .Rotation = FQuat::Identity()}});
    Mesh.Nodes.Add(
        {.Name = "COL_Sphere_Behind", .Transform = {.Location = {-200.0f, 0.0f, 0.0f}, .Rotation = FQuat::Identity()}});
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Box, .Node = -1, .Points = MPhysics3DTest::MakeCorners(50.0f)});
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Box, .Node = 0, .Points = MPhysics3DTest::MakeCorners(50.0f)});
    Mesh.Collision.Add(
        {.Shape = EMeshCollisionShape::Sphere, .Node = 1, .Points = MPhysics3DTest::MakeBall(50.0f, 0.0f)});
    const FAssetId Cart = FAssetId::New();
    const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    Test.Loader->AddMeshData(Cart, MoveTemp(Mesh));
    const MEntity Ground = Test.MakeGround();
    const MEntity Body = Test.Make("Cart", {0.0f, 0.0f, 100.0f});
    Body.AddComponent<FBody3DComponent>();
    Body.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Cart});
    MPhysics3DTestGate& Bumper = Body.AddBehavior<MPhysics3DTestGate>();
    Test.Step(60);
    CHECK(Test.Physics.GetShapeCount(Body) == 3);
    CHECK(Test.Physics.IsTouching(Body, Ground));
    CHECK(Bumper.Entered == 1);
    CHECK(Bumper.Visitor == Ground);
    CHECK(Test.Physics.GetTouching(Ground) == TArray<MEntity>{Body});

    // Lifted off the ground while asleep, it wakes, falls and stops touching once
    FTransformComponent& Transform = Body.EditComponent<FTransformComponent>();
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
    const MEntity Zone = Test.Make("Zone", {200.0f, 0.0f, 0.0f});
    Zone.AddComponent<FCollider3DComponent>({.Radius = 60.0f, .bSensor = true});
    const MEntity Rover = Test.Make("Rover", {0.0f, 0.0f, 0.0f});
    Rover.AddComponent<FBody3DComponent>({.Velocity = {600.0f, 0.0f, 0.0f}});
    Rover.AddComponent<FCollider3DComponent>({.Radius = 20.0f});
    const MEntity Wall = Test.Make("Wall", {800.0f, 0.0f, 0.0f});
    Wall.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {100.0f, 1000.0f, 1000.0f}});
    MPhysics3DTestGate& Gate = Zone.AddBehavior<MPhysics3DTestGate>();
    MPhysics3DTestGate& Bumper = Rover.AddBehavior<MPhysics3DTestGate>();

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
    CHECK(Test.Physics.GetTouching(Wall) == TArray<MEntity>{Rover});

    // Pushed back off the wall, the touch ends: the rover has now left the sensor and the wall
    Rover.EditComponent<FBody3DComponent>().Velocity = {-600.0f, 0.0f, 0.0f};
    Test.Step(10);
    CHECK_FALSE(Test.Physics.IsTouching(Rover, Wall));
    CHECK(Bumper.Left == 2);
}

TEST_CASE(
    "A body switched off in a sensor leaves it, and one whose shape is made again inside stays without new events")
{
    const MPhysics3DTest Test;
    const MEntity Zone = Test.Make("Zone", {});
    Zone.AddComponent<FCollider3DComponent>({.Radius = 100.0f, .bSensor = true});
    const MEntity Ball = Test.Make("Ball", {});
    Ball.AddComponent<FBody3DComponent>();
    Ball.AddComponent<FCollider3DComponent>({.Radius = 20.0f});
    MPhysics3DTestGate& Gate = Zone.AddBehavior<MPhysics3DTestGate>();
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
    Ball.EditComponent<FCollider3DComponent>().Radius = 30.0f;
    Test.Step(2);
    CHECK(Gate.Entered == 2);
    CHECK(Gate.Left == 1);
    CHECK(Test.Physics.IsTouching(Zone, Ball));
}

TEST_CASE("Ray and sphere casts hit the first collider, and overlaps find colliders; both leave out sensors")
{
    const MPhysics3DTest Test;
    const MEntity Ground = Test.MakeGround();
    const MEntity Ball = Test.Make("Ball", {0.0f, 0.0f, 100.0f});
    Ball.AddComponent<FCollider3DComponent>({.Radius = 50.0f});
    const MEntity Zone = Test.Make("Zone", {0.0f, 0.0f, 500.0f});
    Zone.AddComponent<FCollider3DComponent>({.Radius = 50.0f, .bSensor = true});
    Test.Step();

    const TOptional<FHit3D> Hit = Test.Physics.CastRay({0.0f, 0.0f, 1000.0f}, {0.0f, 0.0f, -1000.0f});
    REQUIRE(Hit.IsSet());
    CHECK(Hit->Entity == Ball);
    CHECK(Hit->Point.Z == doctest::Approx(150.0f).epsilon(0.001));
    CHECK(Hit->Normal.Z == doctest::Approx(1.0f).epsilon(0.001));
    CHECK(Hit->Distance == doctest::Approx(850.0f).epsilon(0.001));

    const TOptional<FHit3D> Past = Test.Physics.CastRay({0.0f, 0.0f, 1000.0f}, {0.0f, 0.0f, -1000.0f}, Ball);
    REQUIRE(Past.IsSet());
    CHECK(Past->Entity == Ground);
    CHECK(Past->Point.Z == doctest::Approx(0.0f).epsilon(0.001));
    CHECK_FALSE(Test.Physics.CastRay({0.0f, 0.0f, 1000.0f}, {0.0f, 0.0f, 600.0f}).IsSet());

    const TOptional<FHit3D> Swept = Test.Physics.CastSphere({0.0f, 0.0f, 1000.0f}, {0.0f, 0.0f, -1000.0f}, 20.0f);
    REQUIRE(Swept.IsSet());
    CHECK(Swept->Entity == Ball);
    CHECK(Swept->Distance == doctest::Approx(830.0f).epsilon(0.001));

    CHECK(Test.Physics.OverlapSphere({0.0f, 0.0f, 100.0f}, 10.0f) == TArray<MEntity>{Ball});
    CHECK(Test.Physics.OverlapSphere({0.0f, 0.0f, 500.0f}, 10.0f).IsEmpty());
    CHECK(Test.Physics.OverlapBox({500.0f, 0.0f, 0.0f}, {100.0f, 100.0f, 100.0f}, FQuat::Identity())
        == TArray<MEntity>{Ground});
}

TEST_CASE("Casts and overlaps meet only the layers they ask for, and a layer changed in place moves its shapes")
{
    const MPhysics3DTest Test;
    const MEntity Ground = Test.MakeGround();
    const MEntity Rover = Test.Make("Rover", {0.0f, 0.0f, 100.0f});
    Rover.AddComponent<FCollider3DComponent>({.Radius = 50.0f, .Layer = "Vehicle"});
    Test.Step();
    CHECK(Test.Physics.GetLayerMask("Default") == 1);
    CHECK(Test.Physics.GetLayerMask("Vehicle") == 2);
    CHECK(Test.Physics.GetLayerMask("Debris") == 0);

    // Every layer meets the rover first; leaving Vehicle out meets the ground under it
    const uint64 Solid = MPhysics3D::AllLayers & ~Test.Physics.GetLayerMask("Vehicle");
    const TOptional<FHit3D> Hit = Test.Physics.CastRay({0.0f, 0.0f, 1000.0f}, {0.0f, 0.0f, -1000.0f});
    REQUIRE(Hit.IsSet());
    CHECK(Hit->Entity == Rover);
    const TOptional<FHit3D> Past =
        Test.Physics.CastSphere({0.0f, 0.0f, 1000.0f}, {0.0f, 0.0f, -1000.0f}, 20.0f, {}, Solid);
    REQUIRE(Past.IsSet());
    CHECK(Past->Entity == Ground);
    CHECK(Test.Physics.OverlapSphere({0.0f, 0.0f, 100.0f}, 10.0f, Solid).IsEmpty());
    CHECK(Test.Physics.OverlapBox(
              {0.0f, 0.0f, 100.0f}, {20.0f, 20.0f, 20.0f}, FQuat::Identity(), Test.Physics.GetLayerMask("Vehicle"))
        == TArray<MEntity>{Rover});

    // Back on Default, the same body is met again
    Rover.EditComponent<FCollider3DComponent>().Layer = "Default";
    Test.Step();
    const TOptional<FHit3D> Again = Test.Physics.CastRay({0.0f, 0.0f, 1000.0f}, {0.0f, 0.0f, -1000.0f}, {}, Solid);
    REQUIRE(Again.IsSet());
    CHECK(Again->Entity == Rover);
}

TEST_CASE("Only colliders give layers their bits: a query of a name no collider uses meets nothing, and the 65th name "
          "shares Default")
{
    const MPhysics3DTest Test;
    for (int32 Layer = 1; Layer <= MPhysics3D::MaxLayers; ++Layer)
    {
        const MEntity Entity = Test.Make("Ball", {static_cast<float>(Layer) * 200.0f, 0.0f, 0.0f});
        Entity.AddComponent<FCollider3DComponent>({.Radius = 50.0f, .Layer = FString::Format("Layer{}", Layer)});
    }
    CHECK(Test.Physics.GetLayerMask("Ghost") == 0);
    Test.Step();
    CHECK(Test.Physics.GetLayerMask("Ghost") == 0);

    // 63 names get the bits after Default's; the one too many shares Default's
    uint64 Bits = 1;
    int32 Shared = 0;
    for (int32 Layer = 1; Layer <= MPhysics3D::MaxLayers; ++Layer)
    {
        const uint64 Mask = Test.Physics.GetLayerMask(FString::Format("Layer{}", Layer));
        Shared += Mask == 1 ? 1 : 0;
        Bits |= Mask;
    }
    CHECK(Shared == 1);
    CHECK(Bits == MPhysics3D::AllLayers);
}

TEST_CASE("Only bodies with Body 3D Events report touches, from the middle of where they touch; one that starts "
          "listening hears those it is in")
{
    const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const MEntity Ground = Test.MakeGround();
    const MEntity Crate = Test.Make("Crate", {300.0f, 0.0f, 100.0f});
    Crate.AddComponent<FBody3DComponent>();
    Crate.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {100.0f, 100.0f, 100.0f}});
    Crate.AddComponent<FBody3DEvents>();
    const MEntity Ball = Test.Make("Ball", {-300.0f, 0.0f, 100.0f});
    Ball.AddComponent<FBody3DComponent>();
    Ball.AddComponent<FCollider3DComponent>({.Radius = 50.0f});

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
    CHECK(FMath::Abs(Landed->Point.X - 300.0f) < 5.0f);
    CHECK(FMath::Abs(Landed->Point.Y) < 5.0f);
    CHECK(FMath::Abs(Landed->Point.Z) < 5.0f);
    Test.Step(30);
    CHECK(Test.Physics.IsTouching(Crate, Ground));
    CHECK_FALSE(Test.Physics.IsTouching(Ball, Ground));
    CHECK(Test.Physics.GetTouching(Ground) == TArray<MEntity>{Crate});

    // The ball rests on the ground already, and hears it once it listens
    Ball.AddComponent<FBody3DEvents>();
    Test.Step(2);
    CHECK(Test.Physics.IsTouching(Ball, Ground));
    CHECK(Test.Physics.GetTouching(Ground).Num() == 2);
}
