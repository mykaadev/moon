#include "Assets/MAssetTypes.h"
#include "MPhysics3DTest.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "Scenes/Library/FScene.h"

TEST_CASE("A dynamic body falls with the Moon's gravity, in centimeters, and rests on a static box")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -162.0f));
    const MEntity Ground = Test.MakeGround();
    const MEntity Ball = Test.Make("Ball", FVector(0.0f, 0.0f, 500.0f));
    Ball.AddComponent<FBody3DComponent>();
    Ball.AddComponent<FBody3DEvents>();
    Ball.AddComponent<FCollider3DComponent>().Radius = 50.0f;

    // One second of free fall: z = 500 - 162 / 2, within the error of stepping
    Test.Step(60);
    CHECK(MPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(500.0f - 81.0f).epsilon(0.01));
    CHECK(Ball.GetComponent<FBody3DComponent>().Velocity.Z == doctest::Approx(-162.0f).epsilon(0.01));

    // Then it rests on the ground: its center one radius above the top
    Test.Step(360);
    CHECK(MPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(50.0f).epsilon(0.02));
    CHECK(FMath::Abs(MPhysics3DTest::GetLocation(Ball).X) < 0.1f);
    CHECK(FMath::Abs(MPhysics3DTest::GetLocation(Ball).Y) < 0.1f);
    CHECK(Test.Physics.IsTouching(Ball, Ground));
    CHECK(MPhysics3DTest::GetLocation(Ground).Z == doctest::Approx(-50.0f));
}

TEST_CASE("Boxes and capsules rest on their faces and ends, and a kinematic body moves at its velocity")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const MEntity Ground = Test.MakeGround();
    const MEntity Crate = Test.Make("Crate", FVector(0.0f, 0.0f, 200.0f));
    Crate.AddComponent<FBody3DComponent>();
    Crate.AddComponent<FBody3DEvents>();
    Crate.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 60.0f, 40.0f)));
    const MEntity Pillar = Test.Make("Pillar", FVector(500.0f, 0.0f, 200.0f));
    Pillar.AddComponent<FBody3DComponent>().bFixedRotation = true;
    Pillar.AddComponent(MPhysics3DTest::MakeCapsuleCollider(30.0f, 180.0f));
    const MEntity Platform = Test.Make("Platform", FVector(0.0f, 2000.0f, 0.0f));
    FBody3DComponent Moving;
    Moving.Type = EBody3DType::Kinematic;
    Moving.Velocity = FVector(100.0f, 0.0f, 0.0f);
    Moving.AngularVelocity = FVector(0.0f, 0.0f, 90.0f);
    Platform.AddComponent(Moving);
    Test.Step(120);
    CHECK(MPhysics3DTest::GetLocation(Crate).Z == doctest::Approx(20.0f).epsilon(0.02));
    CHECK(MPhysics3DTest::GetLocation(Pillar).Z == doctest::Approx(90.0f).epsilon(0.02));
    CHECK(Test.Physics.IsTouching(Crate, Ground));

    // Two seconds at 100 cm/s, and half a turn about up: forward now points back
    CHECK(MPhysics3DTest::GetLocation(Platform).X == doctest::Approx(200.0f).epsilon(0.001));
    const FVector Facing = Platform.GetComponent<FTransformComponent>().Local.Rotation.RotateVector(FVector::Forward());
    CHECK(Facing.X == doctest::Approx(-1.0f).epsilon(0.001));

    // A transform that gameplay sets moves the body there at once
    Platform.EditComponent<FTransformComponent>().Local.Location = FVector(0.0f, 3000.0f, 0.0f);
    Test.Step();
    CHECK(MPhysics3DTest::GetLocation(Platform).Y == doctest::Approx(3000.0f));
}

TEST_CASE("A height field from a 16-bit image holds a body, with its rows along X and its columns along -Y")
{
    const FAssetId Flat = FAssetId::New();
    const FAssetId AlongRows = FAssetId::New();
    const FAssetId AlongColumns = FAssetId::New();
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    Test.Loader->AddHeightMap(
        Flat, FGrayImage(3, 3, {32768, 32768, 32768, 32768, 32768, 32768, 32768, 32768, 32768}));
    Test.Loader->AddHeightMap(AlongRows, FGrayImage(3, 3, {0, 0, 0, 32768, 32768, 32768, 65535, 65535, 65535}));
    Test.Loader->AddHeightMap(AlongColumns, FGrayImage(3, 3, {0, 32768, 65535, 0, 32768, 65535, 0, 32768, 65535}));

    // Three fields of 2000 by 2000 cm, black at 0 and white at 1000 cm, far apart along Y
    const auto MakeField = [&Test](FAssetId Image, float Y)
    {
        const MEntity Field = Test.Make("Field", FVector(0.0f, Y, 0.0f));
        Field.AddComponent(MPhysics3DTest::MakeFieldCollider(Image, FVector2(2000.0f, 2000.0f), FVector2(0.0f, 1000.0f)));
        return Field;
    };
    const MEntity FlatField = MakeField(Flat, 0.0f);
    MakeField(AlongRows, 10000.0f);
    MakeField(AlongColumns, 20000.0f);
    const MEntity Ball = Test.Make("Ball", FVector(0.0f, 0.0f, 1000.0f));
    Ball.AddComponent<FBody3DComponent>();
    Ball.AddComponent<FBody3DEvents>();
    Ball.AddComponent<FCollider3DComponent>().Radius = 50.0f;
    Test.Step(180);
    CHECK(MPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(550.0f).epsilon(0.01));
    CHECK(Test.Physics.IsTouching(Ball, FlatField));

    // The image's top row is the back edge, so the ground rises toward +X
    const auto HeightAt = [&Test](float X, float Y)
    {
        const TOptional<FHit3D> Hit = Test.Physics.CastRay(FVector(X, Y, 5000.0f), FVector(X, Y, -5000.0f));
        return Hit.IsSet() ? Hit->Point.Z : -1.0f;
    };
    CHECK(HeightAt(-500.0f, 10000.0f) == doctest::Approx(250.0f).epsilon(0.01));
    CHECK(HeightAt(500.0f, 10000.0f) == doctest::Approx(750.0f).epsilon(0.01));

    // Its left column is the right edge, so the ground rises toward -Y
    CHECK(HeightAt(0.0f, 20500.0f) == doctest::Approx(250.0f).epsilon(0.01));
    CHECK(HeightAt(0.0f, 19500.0f) == doctest::Approx(750.0f).epsilon(0.01));

    // The debug drawing shows the flat field as a grid at its height, not as its bounds
    MDebugDraw& Debug = Test.World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    MDebugCategories Categories;
    Categories.RegisterPhysics();
    Debug.AddCategories(Categories);
    Debug.SetShown(MDebugCategories::Colliders, true);
    TArray<FDebugShape> Shapes;
    FPhysics3DDebug::AddColliderShapes(Debug, *Test.World, 1.0f, Shapes);
    int32 OnFlat = 0;
    for (const FDebugShape& Shape : Shapes)
    {
        if (FMath::Abs(Shape.From.Y - MPhysics3DTest::GetLocation(FlatField).Y) < 1500.0f && Shape.From.X < 4000.0f)
        {
            ++OnFlat;
            CHECK(Shape.From.Z == doctest::Approx(500.0f).epsilon(0.01));
            CHECK(Shape.To.Z == doctest::Approx(500.0f).epsilon(0.01));
        }
    }
    CHECK(OnFlat == 12);

    // A sensor that reaches into a field notices the ball on it, and leaves the field alone
    const MEntity Zone = Test.Make("Zone", FVector(0.0f, 0.0f, 500.0f));
    FCollider3DComponent Around = MPhysics3DTest::MakeBoxCollider(FVector(400.0f, 400.0f, 400.0f));
    Around.bSensor = true;
    Zone.AddComponent(Around);
    Test.Step(2);
    CHECK(MPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(550.0f).epsilon(0.01));
}

TEST_CASE("A height field has no ground over its image's hole cells, which follow the image's rows and columns")
{
    // A flat 3 by 3 field of 2000 by 2000 cm with one hole
    const FAssetId Holed = FAssetId::New();
    const MPhysics3DTest Test;
    FGrayImage Image(3, 3, {32768, 32768, 32768, 32768, 32768, 32768, 32768, 32768, 32768});
    Image.Holes = {0, 1, 0, 0};
    Test.Loader->AddHeightMap(Holed, MoveTemp(Image));
    const MEntity Field = Test.Make("Field", {});
    Field.AddComponent(MPhysics3DTest::MakeFieldCollider(Holed, FVector2(2000.0f, 2000.0f), FVector2(0.0f, 1000.0f)));
    Test.Step();

    // The top row is the back edge (-X) and the right column of cells lies toward -Y
    const auto Hits = [&Test](float X, float Y)
    {
        return Test.Physics.CastRay(FVector(X, Y, 5000.0f), FVector(X, Y, -5000.0f)).IsSet();
    };
    CHECK_FALSE(Hits(-500.0f, -500.0f));
    CHECK(Hits(-500.0f, 500.0f));
    CHECK(Hits(500.0f, -500.0f));
    CHECK(Hits(500.0f, 500.0f));
}

TEST_CASE("An editor's world gives generated entities no bodies, except height fields, the ground made from a scene")
{
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create("Physics3DTests-NoContent", FTestRegistries::GetLinked().GetRegistry<MAssetTypes>()).StealValue();
    MAssetLoader Loader(*Registry, nullptr);
    const FAssetId Flat = FAssetId::New();
    Loader.AddHeightMap(Flat, FGrayImage(2, 2, {0, 0, 0, 0}));
    MSession Session;
    Session.Seed(Loader);
    const TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldType::Edit, &Session);
    MPhysics3D& Physics = World->AddSubsystem<MPhysics3D>(ETickGroup::Physics);
    const auto MakeGenerated = [&World](FVector Location, const FCollider3DComponent& Collider)
    {
        const MEntity Entity = World->CreateEntity("Generated");
        Entity.AddComponent<FGeneratedComponent>();
        Entity.AddComponent<FTransformComponent>().Local.Location = Location;
        Entity.AddComponent(Collider);
        return Entity;
    };
    const MEntity Ground =
        MakeGenerated({}, MPhysics3DTest::MakeFieldCollider(Flat, FVector2(2000.0f, 2000.0f), FVector2(0.0f, 100.0f)));
    const MEntity Rock =
        MakeGenerated(FVector(5000.0f, 0.0f, 0.0f), MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 100.0f, 100.0f)));
    World->EditUpdate(1.0f / 60.0f);
    CHECK(Physics.GetShapeCount(Ground) == 1);
    CHECK(Physics.GetShapeCount(Rock) == 0);
    CHECK(Physics.CastRay(FVector(0.0f, 0.0f, 1000.0f), FVector(0.0f, 0.0f, -1000.0f)).IsSet());
}

TEST_CASE(
    "A dynamic body too heavy for single precision is made lighter, and falls; so is a kinematic one made dynamic")
{
    // Capped inertia of 1e12 kg m^2 gives this mass for a box 400 m across
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const float Capped = 1.0e12f * 6.0f / (400.0f * 400.0f);
    const MEntity Block = Test.Make("Block", FVector(0.0f, 0.0f, 0.0f));
    Block.AddComponent<FBody3DComponent>();
    Block.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(40000.0f, 40000.0f, 40000.0f)));
    const MEntity Platform = Test.Make("Platform", FVector(100000.0f, 0.0f, 0.0f));
    Platform.AddComponent<FBody3DComponent>().Type = EBody3DType::Kinematic;
    Platform.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(40000.0f, 40000.0f, 40000.0f)));
    Test.Step(1);
    CHECK(Test.Physics.GetMass(Block) == doctest::Approx(Capped).epsilon(0.01));

    Platform.EditComponent<FBody3DComponent>().Type = EBody3DType::Dynamic;
    Test.Step(30);
    CHECK(Test.Physics.GetMass(Platform) == doctest::Approx(Capped).epsilon(0.01));
    CHECK(Block.GetComponent<FBody3DComponent>().Velocity.Z < -400.0f);
    CHECK(Platform.GetComponent<FBody3DComponent>().Velocity.Z < -400.0f);
}

TEST_CASE("Continuous collision stops a small, fast body at a thin wall")
{
    const MPhysics3DTest Test;
    const MEntity Wall = Test.Make("Wall", FVector(500.0f, 0.0f, 0.0f));
    Wall.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(10.0f, 500.0f, 500.0f)));
    const MEntity Bullet = Test.Make("Bullet", FVector(0.0f, 0.0f, 0.0f));
    Bullet.AddComponent<FBody3DComponent>().Velocity = FVector(30000.0f, 0.0f, 0.0f);
    Bullet.AddComponent<FCollider3DComponent>().Radius = 5.0f;
    Test.Step(10);
    CHECK(MPhysics3DTest::GetLocation(Bullet).X < 500.0f);
}

TEST_CASE("Bodies follow their entities: switched off, destroyed or changed")
{
    const MPhysics3DTest Test;
    const MEntity Rock = Test.Make("Rock", FVector(0.0f, 0.0f, 0.0f));
    Rock.AddComponent<FCollider3DComponent>();
    const MEntity Probe = Test.Make("Probe", FVector(500.0f, 0.0f, 0.0f));
    Probe.AddComponent<FBody3DComponent>().Velocity = FVector(10.0f, 0.0f, 0.0f);
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 2);

    // A changed collider makes the body again, where the entity is now, at its speed
    Probe.AddComponent<FCollider3DComponent>().Radius = 30.0f;
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 2);
    CHECK(Probe.GetComponent<FBody3DComponent>().Velocity.X == doctest::Approx(10.0f));
    CHECK(Test.Physics.OverlapSphere(FVector(500.0f, 0.0f, 0.0f), 1.0f) == TArray<MEntity>{Probe});

    // A switched off entity keeps its body, out of the physics world until it is switched on
    Rock.SetActive(false);
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 2);
    CHECK(Test.Physics.OverlapSphere({}, 1.0f).IsEmpty());
    Rock.SetActive(true);
    Probe.Destroy();
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 1);
    CHECK(Test.Physics.OverlapSphere({}, 1.0f) == TArray<MEntity>{Rock});
}

TEST_CASE("A body changed in place keeps sleeping and touching, also after the origin moves")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const MEntity Ground = Test.MakeGround();
    const MEntity Ball = Test.Make("Ball", FVector(0.0f, 0.0f, 50.0f));
    Ball.AddComponent<FBody3DComponent>();
    Ball.AddComponent<FCollider3DComponent>().Radius = 50.0f;
    MPhysics3DTestGate& Gate = Ball.AddBehavior<MPhysics3DTestGate>();
    Test.Step(300);
    REQUIRE(Test.Physics.IsTouching(Ball, Ground));
    REQUIRE(Test.Physics.GetTakenCount() == 0);

    // A new damping or friction is taken once; the body still sleeps, so nothing moves after
    Ball.EditComponent<FBody3DComponent>().LinearDamping = 0.5f;
    Ball.EditComponent<FCollider3DComponent>().Friction = 0.9f;
    Test.Step();
    CHECK(Test.Physics.GetTakenCount() == 1);
    Test.Step();
    CHECK(Test.Physics.GetTakenCount() == 0);
    CHECK(Gate.Entered == 1);

    // The origin moves under everything: the bodies are not set anywhere, and sleep on
    const FVector Offset = FVector(50000.0f, 0.0f, 0.0f);
    Test.World->ShiftOrigin(Offset);
    Test.Step();
    Ball.EditComponent<FBody3DComponent>().AngularDamping = 0.5f;
    Test.Step();
    Test.Step();
    CHECK(Test.Physics.GetTakenCount() == 0);
    CHECK(Gate.Entered == 1);
    CHECK(Gate.Left == 0);

    // A new radius makes the shape again, on the same body
    Ball.EditComponent<FCollider3DComponent>().Radius = 60.0f;
    Test.Step(120);
    CHECK(Test.Physics.GetBodyCount() == 2);
    CHECK(MPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(60.0f).epsilon(0.02));
}

TEST_CASE("What rests on a floor without a body falls when the floor moves away, listened to or not")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const MEntity Trapdoor = Test.MakeGround();
    const MEntity Crate = Test.Make("Crate", FVector(0.0f, 0.0f, 50.0f));
    const MEntity Heard = Test.Make("Heard", FVector(500.0f, 0.0f, 50.0f));
    Heard.AddComponent<FBody3DEvents>();
    const MEntity Apart = Test.Make("Apart", FVector(0.0f, 9000.0f, 50.0f));
    const MEntity Shelf = Test.Make("Shelf", FVector(0.0f, 9000.0f, -50.0f));
    Shelf.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 100.0f, 100.0f)));
    for (const MEntity Entity : {Crate, Heard, Apart})
    {
        Entity.AddComponent<FBody3DComponent>();
        Entity.AddComponent<FCollider3DComponent>().Shape = ECollider3DShape::Box;
    }
    Test.Step(120);
    REQUIRE(Test.IsAsleep(Crate));
    REQUIRE(Test.IsAsleep(Heard));
    REQUIRE(Test.Physics.IsTouching(Heard, Trapdoor));

    // Half a second of free fall is 122.5 cm; what lies on another floor sleeps on
    Trapdoor.EditComponent<FTransformComponent>().Local.Location.X = 20000.0f;
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Crate).Z == doctest::Approx(50.0f - 122.5f).epsilon(0.05));
    CHECK(MPhysics3DTest::GetLocation(Heard).Z == doctest::Approx(50.0f - 122.5f).epsilon(0.05));
    CHECK_FALSE(Test.Physics.IsTouching(Heard, Trapdoor));
    CHECK(Test.IsAsleep(Apart));
}

TEST_CASE("A wall without a body that is set into a body at rest, or switched on there, pushes it out, and a sensor lets it sleep")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    Test.MakeGround();
    const MEntity Crate = Test.Make("Crate", FVector(0.0f, 0.0f, 50.0f));
    const MEntity Other = Test.Make("Other", FVector(0.0f, 1000.0f, 50.0f));
    const MEntity Wall = Test.Make("Wall", FVector(500.0f, 0.0f, 50.0f));
    const MEntity Gate = Test.Make("Gate", FVector(80.0f, 1000.0f, 50.0f));
    for (const MEntity Entity : {Crate, Other, Wall, Gate})
    {
        Entity.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 100.0f, 100.0f)));
    }
    Crate.AddComponent<FBody3DComponent>();
    Other.AddComponent<FBody3DComponent>();
    Gate.SetActive(false);
    Test.Step(120);
    REQUIRE(Test.IsAsleep(Crate));
    REQUIRE(Test.IsAsleep(Other));

    // A sensor notices the crate without a touch
    const MEntity Sensor = Test.Make("Sensor", FVector(-500.0f, 0.0f, 50.0f));
    Sensor.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 100.0f, 100.0f))).bSensor = true;
    Test.Step(1);
    Sensor.EditComponent<FTransformComponent>().Local.Location.X = 0.0f;
    Test.Step(1);
    CHECK(Test.Physics.IsTouching(Sensor, Crate));
    CHECK(Test.IsAsleep(Crate));

    // Each wall reaches 20 cm into its crate
    Wall.EditComponent<FTransformComponent>().Local.Location.X = 80.0f;
    Test.Step(60);
    CHECK(MPhysics3DTest::GetLocation(Crate).X == doctest::Approx(-20.0f).epsilon(0.1));
    CHECK(Test.IsAsleep(Other));
    Gate.SetActive(true);
    Test.Step(60);
    CHECK(MPhysics3DTest::GetLocation(Other).X == doctest::Approx(-20.0f).epsilon(0.1));
}

TEST_CASE("A body that hovers asleep falls once its gravity scale is set")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const MEntity Crate = Test.Make("Crate", FVector(0.0f, 0.0f, 500.0f));
    Crate.AddComponent<FBody3DComponent>().GravityScale = 0.0f;
    Crate.AddComponent<FCollider3DComponent>().Shape = ECollider3DShape::Box;
    Test.Step(60);
    REQUIRE(Test.IsAsleep(Crate));

    // Half a second of free fall is 122.5 cm
    Crate.EditComponent<FBody3DComponent>().GravityScale = 1.0f;
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Crate).Z == doctest::Approx(500.0f - 122.5f).epsilon(0.01));
}

TEST_CASE("A new gravity in the scene moves the bodies that sleep, but not one that no gravity pulls")
{
    const MPhysics3DTest Test;
    const MEntity Crate = Test.Make("Crate", FVector(0.0f, 0.0f, 500.0f));
    Crate.AddComponent<FBody3DComponent>();
    const MEntity Balloon = Test.Make("Balloon", FVector(300.0f, 0.0f, 500.0f));
    Balloon.AddComponent<FBody3DComponent>().GravityScale = 0.0f;
    for (const MEntity Entity : {Crate, Balloon})
    {
        Entity.AddComponent<FCollider3DComponent>().Shape = ECollider3DShape::Box;
    }
    Test.Step(60);
    REQUIRE(Test.IsAsleep(Crate));

    // Half a second of free fall is 122.5 cm
    FScene::FindSettings(*Test.World).EditComponent<FPhysics3DSettings>().Gravity = FVector(0.0f, 0.0f, -980.0f);
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Crate).Z == doctest::Approx(500.0f - 122.5f).epsilon(0.01));
    CHECK(MPhysics3DTest::GetLocation(Balloon).Z == 500.0f);
    CHECK(Test.IsAsleep(Balloon));
}

TEST_CASE(
    "A body switched from Dynamic to Kinematic stops falling and keeps its speed, and falls again when switched back")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const MEntity Crate = Test.Make("Crate", FVector(0.0f, 0.0f, 1000.0f));
    Crate.AddComponent<FBody3DComponent>().Velocity = FVector(100.0f, 0.0f, 0.0f);
    Crate.AddComponent<FCollider3DComponent>().Shape = ECollider3DShape::Box;
    Test.Step(30);
    const float FallSpeed = Crate.GetComponent<FBody3DComponent>().Velocity.Z;
    REQUIRE(FallSpeed < -400.0f);

    Crate.EditComponent<FBody3DComponent>().Type = EBody3DType::Kinematic;
    Test.Step(30);
    CHECK(Crate.GetComponent<FBody3DComponent>().Velocity.Z == doctest::Approx(FallSpeed).epsilon(0.01));
    CHECK(Crate.GetComponent<FBody3DComponent>().Velocity.X == doctest::Approx(100.0f).epsilon(0.01));
    CHECK(Test.Physics.GetBodyCount() == 1);

    Crate.EditComponent<FBody3DComponent>().Type = EBody3DType::Dynamic;
    Test.Step(30);
    CHECK(Crate.GetComponent<FBody3DComponent>().Velocity.Z < FallSpeed - 400.0f);
}

TEST_CASE("A kinematic body moved by its transform carries what rests on it; a teleport sets it there")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const MEntity Platform = Test.Make("Platform", FVector(0.0f, 0.0f, -50.0f));
    Platform.AddComponent<FBody3DComponent>().Type = EBody3DType::Kinematic;
    FCollider3DComponent Rough = MPhysics3DTest::MakeBoxCollider(FVector(2000.0f, 2000.0f, 100.0f));
    Rough.Friction = 1.0f;
    Platform.AddComponent(Rough);
    const MEntity Crate = Test.Make("Crate", FVector(0.0f, 0.0f, 50.0f));
    Crate.AddComponent<FBody3DComponent>();
    Rough.Size = FVector(100.0f, 100.0f, 100.0f);
    Crate.AddComponent(Rough);
    Test.Step(60);

    // Moved a little each step, it sweeps there: the crate rides along
    for (int32 Index = 0; Index < 60; ++Index)
    {
        Platform.EditComponent<FTransformComponent>().Local.Location.X += 2.0f;
        Test.Step();
    }
    CHECK(MPhysics3DTest::GetLocation(Platform).X == doctest::Approx(120.0f));
    CHECK(MPhysics3DTest::GetLocation(Crate).X == doctest::Approx(120.0f).epsilon(0.05));

    // Left alone, it stays where it was sent, with the speed gameplay gave it
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Platform).X == doctest::Approx(120.0f));
    CHECK(Platform.GetComponent<FBody3DComponent>().Velocity.X == doctest::Approx(0.0f));
    CHECK(Test.Physics.OverlapBox(FVector(1050.0f, 0.0f, -50.0f), FVector(50.0f, 50.0f, 50.0f), FQuat::Identity())
        == TArray<MEntity>{Platform});

    // A teleport sets it there: nothing is carried, so the crate stays and falls off
    Platform.EditComponent<FTransformComponent>().Local.Location.X = 5000.0f;
    Platform.EditComponent<FTransformComponent>().bTeleport = true;
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Crate).X == doctest::Approx(120.0f).epsilon(0.05));
    CHECK(MPhysics3DTest::GetLocation(Crate).Z < 0.0f);
}

TEST_CASE("A teleport that a small move follows before the next step drags nothing along")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const MEntity Platform = Test.Make("Platform", FVector(0.0f, 0.0f, -50.0f));
    Platform.AddComponent<FBody3DComponent>().Type = EBody3DType::Kinematic;
    Platform.AddComponent<FCollider3DComponent>().Shape = ECollider3DShape::Box;
    const MEntity Crate = Test.Make("Crate", FVector(0.0f, 0.0f, 50.0f));
    Crate.AddComponent<FBody3DComponent>();
    Crate.AddComponent<FCollider3DComponent>().Shape = ECollider3DShape::Box;
    Test.Step(30);

    // The frame between the steps computes the teleport, then a move comes on top
    Platform.EditComponent<FTransformComponent>().Local.Location.X = 1000.0f;
    Platform.EditComponent<FTransformComponent>().bTeleport = true;
    Test.World->Update(1.0f / 60.0f);
    Platform.EditComponent<FTransformComponent>().Local.Location.X = 1001.0f;
    Test.Step(5);

    // Swept there, its friction would give the crate a speed
    CHECK(FMath::Abs(Crate.GetComponent<FBody3DComponent>().Velocity.X) < 0.1f);
    CHECK(MPhysics3DTest::GetLocation(Platform).X == doctest::Approx(1001.0f));
}

TEST_CASE("A sleeping kinematic body moved too slowly to wake still goes where it is sent")
{
    const MPhysics3DTest Test;
    const MEntity Lift = Test.Make("Lift", FVector(0.0f, 0.0f, -5.0f));
    Lift.AddComponent<FBody3DComponent>().Type = EBody3DType::Kinematic;
    Lift.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(200.0f, 200.0f, 10.0f)));
    Test.Step(120);

    // Half a millimeter a step is below the speed that wakes a body
    for (int32 Index = 0; Index < 100; ++Index)
    {
        Lift.EditComponent<FTransformComponent>().Local.Location.Z += 0.05f;
        Test.Step();
    }
    const TOptional<FHit3D> Top = Test.Physics.CastRay(FVector(0.0f, 0.0f, 100.0f), FVector(0.0f, 0.0f, -100.0f));
    REQUIRE(Top.IsSet());
    CHECK(Top->Point.Z == doctest::Approx(5.0f).epsilon(0.02));
}

TEST_CASE("A kinematic child of a moving body follows it, and keeps its place on it")
{
    const MPhysics3DTest Test;
    const MEntity Rover = Test.Make("Rover", {});
    FBody3DComponent Turning;
    Turning.Velocity = FVector(300.0f, 0.0f, 0.0f);
    Turning.AngularVelocity = FVector(0.0f, 0.0f, 30.0f);
    Rover.AddComponent(Turning);
    Rover.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 100.0f, 40.0f)));
    const MEntity Mast = Test.Make("Mast", FVector(0.0f, 0.0f, 80.0f));
    REQUIRE(Mast.SetParent(Rover));
    Mast.AddComponent<FBody3DComponent>().Type = EBody3DType::Kinematic;
    Mast.AddComponent<FCollider3DComponent>().Radius = 10.0f;
    Test.Step(60);
    CHECK(Mast.GetComponent<FTransformComponent>().Local.Location.Equals(FVector(0.0f, 0.0f, 80.0f), 0.01f));
    const FVector Top = MPhysics3DTest::GetLocation(Rover) + FVector(0.0f, 0.0f, 80.0f);
    CHECK(MPhysics3DTest::GetLocation(Mast).Equals(Top, 0.01f));

    // Its body is where it is, one step behind at most
    CHECK(Test.Physics.OverlapSphere(Top, 12.0f) == TArray<MEntity>{Mast});
}

TEST_CASE("The same scene, changed the same way, gives the same result to the bit")
{
    const auto Run = []()
    {
        MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
        Test.MakeGround();
        const MEntity Paddle = Test.Make("Paddle", FVector(-400.0f, 0.0f, 40.0f));
        Paddle.AddComponent<FBody3DComponent>().Type = EBody3DType::Kinematic;
        Paddle.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(40.0f, 800.0f, 80.0f)));
        TArray<MEntity> Balls;
        for (int32 Index = 0; Index < 60; ++Index)
        {
            const MEntity Ball = Test.Make("Ball",
                FVector(static_cast<float>(Index % 6) * 60.0f - 150.0f, static_cast<float>(Index / 6) * 60.0f - 300.0f,
                    100.0f));
            Ball.AddComponent<FBody3DComponent>();
            Ball.AddComponent<FCollider3DComponent>().Radius = 25.0f;
            Balls.Add(Ball);
        }
        for (int32 Step = 0; Step < 180; ++Step)
        {
            Paddle.EditComponent<FTransformComponent>().Local.Location.X += 3.0f;
            if (Step == 30)
            {
                Balls[3].EditComponent<FBody3DComponent>().LinearDamping = 2.0f;
                Balls[4].EditComponent<FCollider3DComponent>().Radius = 20.0f;
                Balls[5].SetActive(false);
            }
            if (Step == 60)
            {
                Balls[5].SetActive(true);
                Balls[6].EditComponent<FBody3DComponent>().Type = EBody3DType::Kinematic;
            }
            Test.Step();
        }
        TArray<FVector> Locations;
        for (const MEntity Ball : Balls)
        {
            Locations.Add(MPhysics3DTest::GetLocation(Ball));
        }
        return Locations;
    };
    const TArray<FVector> First = Run();
    const TArray<FVector> Second = Run();
    REQUIRE(First.Num() == Second.Num());
    int32 Different = 0;
    for (int32 Index = 0; Index < First.Num(); ++Index)
    {
        Different += First[Index] == Second[Index] ? 0 : 1;
    }
    CHECK(Different == 0);
}
