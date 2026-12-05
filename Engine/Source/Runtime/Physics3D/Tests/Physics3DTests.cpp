#include "Physics3D/MPhysics3D.h"
#include "Jobs/MJobSystem.h"
#include "Debug/MDebugDraw.h"
#include "Physics3D/Debug/FPhysics3DDebug.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"

#include <doctest/doctest.h>

// A world with 3D physics, stepped at 60 steps a second, as the application steps a game
class FPhysics3DTest final
{
public: // Functions
    /** A world with physics, and World Settings with Gravity */
    explicit FPhysics3DTest(FVector Gravity = {}, MJobSystem* Jobs = nullptr)
        : Registry(MAssetRegistry::Create("Physics3DTests-NoContent").StealValue())
        , Loader(MakeUnique<MAssetLoader>(*Registry, nullptr))
        , World(MWorld::Create())
        , Physics(World->AddSubsystem<MPhysics3D>(ETickGroup::Physics, Jobs, Loader.Get()))
    {
        const MEntity Settings = World->CreateEntity("World Settings");
        Settings.Add<FSceneSettingsComponent>();
        Settings.Add<FPhysics3DSettings>({.Gravity = Gravity});
    }

    /** An entity at Location, in centimeters */
    [[nodiscard]] MEntity Make(FStringView Name, FVector Location) const
    {
        const MEntity Entity = World->CreateEntity(Name);
        Entity.Add<FTransformComponent>();
        Entity.Edit<FTransformComponent>().Local.Location = Location;
        return Entity;
    }

    /** A static box of Size whose top is at Height, around the origin */
    MEntity MakeGround(float Height = 0.0f, FVector Size = {10000.0f, 10000.0f, 100.0f}) const
    {
        const MEntity Ground = Make("Ground", {0.0f, 0.0f, Height - Size.Z * 0.5f});
        Ground.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = Size});
        return Ground;
    }

    /** Takes Steps fixed steps */
    void Step(int32 Steps = 1) const
    {
        for (int32 Index = 0; Index < Steps; ++Index)
        {
            World->FixedUpdate(1.0f / 60.0f);
        }
    }

    /** Where Entity is in the world, in centimeters */
    [[nodiscard]] static FVector GetLocation(MEntity Entity) { return Entity.ComputeWorldTransform().Location; }

    /** A mesh whose triangles use each of Points, so its hull is the hull of Points */
    [[nodiscard]] static FMeshData MakeMesh(TArrayView<const FVector> Points)
    {
        FMeshData Mesh;
        for (const FVector& Point : Points)
        {
            Mesh.Vertices.Add({.Position = Point});
        }
        for (int32 Index = 0; Index < Points.Num(); ++Index)
        {
            Mesh.Indices.Add(static_cast<uint32>(Index));
            Mesh.Indices.Add(static_cast<uint32>((Index + 1) % Points.Num()));
            Mesh.Indices.Add(static_cast<uint32>((Index + 2) % Points.Num()));
        }
        Mesh.Sections.Add({.IndexCount = static_cast<uint32>(Mesh.Indices.Num())});
        return Mesh;
    }

    /** Takes Steps fixed steps, and gives the milliseconds a step spent in the trace zone Zone, on average; 0 when tracing is compiled out */
    [[nodiscard]] double MeasureZone(FStringView Zone, int32 Steps) const
    {
        // The frame open now holds the zones of earlier steps: it is closed, then dropped
        FTrace::BeginFrame();
        FTrace::Clear();
        for (int32 Index = 0; Index < Steps; ++Index)
        {
            Step();
            FTrace::BeginFrame();
        }
        double Total = 0.0;
        FTrace::ReadFrames([Zone, &Total](TArrayView<const FTraceFrame> Frames)
        {
            for (const FTraceFrame& Frame : Frames)
            {
                for (const FTraceTimer& Timer : FTrace::ComputeTimers(Frame))
                {
                    Total += Timer.Name == Zone ? Timer.InclusiveMilliseconds : 0.0;
                }
            }
        });
        FTrace::Clear();
        return Total / static_cast<double>(Steps);
    }

public: // Variables
    /** An empty index of assets, for the loader */
    TUniquePtr<MAssetRegistry> Registry;

    /** The meshes and height maps of colliders, which tests add */
    TUniquePtr<MAssetLoader> Loader;

    /** The world */
    TUniquePtr<MWorld> World;

    /** Its physics */
    MPhysics3D& Physics;
};

TEST_CASE("A dynamic body falls with the Moon's gravity, in centimeters, and rests on a static box")
{
    const FPhysics3DTest Test({0.0f, 0.0f, -162.0f});
    const MEntity Ground = Test.MakeGround();
    const MEntity Ball = Test.Make("Ball", {0.0f, 0.0f, 500.0f});
    Ball.Add<FBody3DComponent>();
    Ball.Add<FCollider3DComponent>({.Radius = 50.0f});

    // One second of free fall: z = 500 - 162 / 2, within the error of stepping
    Test.Step(60);
    CHECK(FPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(500.0f - 81.0f).epsilon(0.01));
    CHECK(Ball.Get<FBody3DComponent>().Velocity.Z == doctest::Approx(-162.0f).epsilon(0.01));

    // Then it rests on the ground: its center one radius above the top
    Test.Step(360);
    CHECK(FPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(50.0f).epsilon(0.02));
    CHECK(FMath::Abs(FPhysics3DTest::GetLocation(Ball).X) < 0.1f);
    CHECK(FMath::Abs(FPhysics3DTest::GetLocation(Ball).Y) < 0.1f);
    CHECK(Test.Physics.IsTouching(Ball, Ground));
    CHECK(FPhysics3DTest::GetLocation(Ground).Z == doctest::Approx(-50.0f));
}

TEST_CASE("Boxes and capsules rest on their faces and ends, and a kinematic body moves at its velocity")
{
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const MEntity Ground = Test.MakeGround();
    const MEntity Crate = Test.Make("Crate", {0.0f, 0.0f, 200.0f});
    Crate.Add<FBody3DComponent>();
    Crate.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {100.0f, 60.0f, 40.0f}});
    const MEntity Pillar = Test.Make("Pillar", {500.0f, 0.0f, 200.0f});
    Pillar.Add<FBody3DComponent>({.bFixedRotation = true});
    Pillar.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Capsule, .Radius = 30.0f, .Height = 180.0f});
    const MEntity Platform = Test.Make("Platform", {0.0f, 2000.0f, 0.0f});
    Platform.Add<FBody3DComponent>({.Type = EBody3DType::Kinematic, .Velocity = {100.0f, 0.0f, 0.0f}, .AngularVelocity = {0.0f, 0.0f, 90.0f}});
    Test.Step(120);
    CHECK(FPhysics3DTest::GetLocation(Crate).Z == doctest::Approx(20.0f).epsilon(0.02));
    CHECK(FPhysics3DTest::GetLocation(Pillar).Z == doctest::Approx(90.0f).epsilon(0.02));
    CHECK(Test.Physics.IsTouching(Crate, Ground));

    // Two seconds at 100 cm/s, and half a turn about up: forward now points back
    CHECK(FPhysics3DTest::GetLocation(Platform).X == doctest::Approx(200.0f).epsilon(0.001));
    const FVector Facing = Platform.Get<FTransformComponent>().Local.Rotation.RotateVector(FVector::Forward());
    CHECK(Facing.X == doctest::Approx(-1.0f).epsilon(0.001));

    // A transform that gameplay sets moves the body there at once
    Platform.Edit<FTransformComponent>().Local.Location = {0.0f, 3000.0f, 0.0f};
    Test.Step();
    CHECK(FPhysics3DTest::GetLocation(Platform).Y == doctest::Approx(3000.0f));
}

TEST_CASE("A height field from a 16-bit image holds a body, with its rows along X and its columns along -Y")
{
    const FAssetId Flat = FAssetId::New();
    const FAssetId AlongRows = FAssetId::New();
    const FAssetId AlongColumns = FAssetId::New();
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    Test.Loader->AddHeightMap(Flat, FGrayImage{.Width = 3, .Height = 3, .Pixels = {32768, 32768, 32768, 32768, 32768, 32768, 32768, 32768, 32768}});
    Test.Loader->AddHeightMap(AlongRows, FGrayImage{.Width = 3, .Height = 3, .Pixels = {0, 0, 0, 32768, 32768, 32768, 65535, 65535, 65535}});
    Test.Loader->AddHeightMap(AlongColumns, FGrayImage{.Width = 3, .Height = 3, .Pixels = {0, 32768, 65535, 0, 32768, 65535, 0, 32768, 65535}});

    // Three fields of 2000 by 2000 cm, black at 0 and white at 1000 cm, far apart along Y
    const auto MakeField = [&Test](FAssetId Image, float Y)
    {
        const MEntity Field = Test.Make("Field", {0.0f, Y, 0.0f});
        Field.Add<FCollider3DComponent>({.Shape = ECollider3DShape::HeightField, .Size = {2000.0f, 2000.0f, 0.0f}, .HeightMap = Image, .HeightRange = {0.0f, 1000.0f}});
        return Field;
    };
    const MEntity FlatField = MakeField(Flat, 0.0f);
    MakeField(AlongRows, 10000.0f);
    MakeField(AlongColumns, 20000.0f);
    const MEntity Ball = Test.Make("Ball", {0.0f, 0.0f, 1000.0f});
    Ball.Add<FBody3DComponent>();
    Ball.Add<FCollider3DComponent>({.Radius = 50.0f});
    Test.Step(180);
    CHECK(FPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(550.0f).epsilon(0.01));
    CHECK(Test.Physics.IsTouching(Ball, FlatField));

    // The image's top row is the back edge, so the ground rises toward +X
    const auto HeightAt = [&Test](float X, float Y)
    {
        const TOptional<FHit3D> Hit = Test.Physics.CastRay({X, Y, 5000.0f}, {X, Y, -5000.0f});
        return Hit.IsSet() ? Hit->Point.Z : -1.0f;
    };
    CHECK(HeightAt(-500.0f, 10000.0f) == doctest::Approx(250.0f).epsilon(0.01));
    CHECK(HeightAt(500.0f, 10000.0f) == doctest::Approx(750.0f).epsilon(0.01));

    // Its left column is the right edge, so the ground rises toward -Y
    CHECK(HeightAt(0.0f, 20500.0f) == doctest::Approx(250.0f).epsilon(0.01));
    CHECK(HeightAt(0.0f, 19500.0f) == doctest::Approx(750.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.GetOutline(FlatField).IsEmpty());

    // A sensor that reaches into a field notices the ball on it, and leaves the field alone
    const MEntity Zone = Test.Make("Zone", {0.0f, 0.0f, 500.0f});
    Zone.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {400.0f, 400.0f, 400.0f}, .bSensor = true});
    Test.Step(2);
    CHECK(FPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(550.0f).epsilon(0.01));
}

TEST_CASE("A convex hull from a mesh's points follows the entity's scale, and rests on the ground")
{
    const FAssetId Cube = FAssetId::New();
    TArray<FVector> Corners;
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        Corners.Add({(Corner & 1) != 0 ? 50.0f : -50.0f, (Corner & 2) != 0 ? 50.0f : -50.0f, (Corner & 4) != 0 ? 50.0f : -50.0f});
    }
    Corners.Add({0.0f, 0.0f, 0.0f});
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    Test.Loader->AddMeshData(Cube, FPhysics3DTest::MakeMesh(Corners));
    Test.MakeGround();
    const MEntity Rock = Test.Make("Rock", {0.0f, 0.0f, 300.0f});
    Rock.Edit<FTransformComponent>().Local.Scale = {2.0f, 2.0f, 2.0f};
    Rock.Add<FBody3DComponent>();
    Rock.Add<FCollider3DComponent>({.Shape = ECollider3DShape::ConvexHull, .Mesh = Cube});
    Test.Step(120);
    CHECK(FPhysics3DTest::GetLocation(Rock).Z == doctest::Approx(100.0f).epsilon(0.02));

    // Its outline: the cube's twelve edges, in pairs of points, scaled
    const TArrayView<const FVector> Outline = Test.Physics.GetOutline(Rock);
    CHECK(Outline.Num() >= 24);
    for (const FVector& Point : Outline)
    {
        CHECK(FMath::Abs(Point.X) == doctest::Approx(100.0f).epsilon(0.001));
    }

    // A mesh that cannot be read gives no shape, and the body stays
    const MEntity Missing = Test.Make("Missing", {1000.0f, 0.0f, 300.0f});
    Missing.Add<FCollider3DComponent>({.Shape = ECollider3DShape::ConvexHull, .Mesh = FAssetId::New()});
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 3);
}

TEST_CASE("A convex hull is made again when its mesh changes, for the colliders made after")
{
    const auto MakeCube = [](float Half)
    {
        TArray<FVector> Corners;
        for (int32 Corner = 0; Corner < 8; ++Corner)
        {
            Corners.Add({(Corner & 1) != 0 ? Half : -Half, (Corner & 2) != 0 ? Half : -Half, (Corner & 4) != 0 ? Half : -Half});
        }
        return FPhysics3DTest::MakeMesh(Corners);
    };
    const FPhysics3DTest Test;
    const FAssetId Rock = FAssetId::New();
    Test.Loader->AddMeshData(Rock, MakeCube(50.0f));
    const MEntity Before = Test.Make("Before", {0.0f, 0.0f, 0.0f});
    Before.Add<FCollider3DComponent>({.Shape = ECollider3DShape::ConvexHull, .Mesh = Rock});
    Test.Step();

    // The mesh grows to twice the size; a collider made now takes the new hull, the one made before keeps its own
    Test.Loader->AddMeshData(Rock, MakeCube(100.0f));
    const MEntity After = Test.Make("After", {1000.0f, 0.0f, 0.0f});
    After.Add<FCollider3DComponent>({.Shape = ECollider3DShape::ConvexHull, .Mesh = Rock});
    Test.Step();
    REQUIRE_FALSE(Test.Physics.GetOutline(Before).IsEmpty());
    REQUIRE_FALSE(Test.Physics.GetOutline(After).IsEmpty());
    for (const FVector& Point : Test.Physics.GetOutline(Before))
    {
        CHECK(FMath::Abs(Point.X) == doctest::Approx(50.0f).epsilon(0.001));
    }
    for (const FVector& Point : Test.Physics.GetOutline(After))
    {
        CHECK(FMath::Abs(Point.X) == doctest::Approx(100.0f).epsilon(0.001));
    }
}

TEST_CASE("A convex hull of a round mesh with many points keeps fewer corners, and rests on the ground")
{
    // A ball of 50 cm from rings of points: its full hull has more edges than one hull may hold
    const FAssetId Ball = FAssetId::New();
    TArray<FVector> Points;
    for (int32 Ring = 1; Ring < 20; ++Ring)
    {
        const float Polar = FMath::Pi * static_cast<float>(Ring) / 20.0f;
        for (int32 Step = 0; Step < 30; ++Step)
        {
            const float Around = 2.0f * FMath::Pi * static_cast<float>(Step) / 30.0f;
            Points.Add(FVector{FMath::Sin(Polar) * FMath::Cos(Around), FMath::Sin(Polar) * FMath::Sin(Around), FMath::Cos(Polar)} * 50.0f);
        }
    }
    Points.Add({0.0f, 0.0f, 50.0f});
    Points.Add({0.0f, 0.0f, -50.0f});
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    Test.Loader->AddMeshData(Ball, FPhysics3DTest::MakeMesh(Points));
    Test.MakeGround();
    const MEntity Rock = Test.Make("Rock", {0.0f, 0.0f, 200.0f});
    Rock.Add<FBody3DComponent>();
    Rock.Add<FCollider3DComponent>({.Shape = ECollider3DShape::ConvexHull, .Mesh = Ball});
    Test.Step(180);

    // Its corners are points of the ball, so it rests a little lower than the ball would
    CHECK_FALSE(Test.Physics.GetOutline(Rock).IsEmpty());
    CHECK(FPhysics3DTest::GetLocation(Rock).Z > 40.0f);
    CHECK(FPhysics3DTest::GetLocation(Rock).Z < 51.0f);
}

TEST_CASE("A convex hull of a rounded mesh of thousands of points keeps a shape")
{
    // A ball of 2,000 points, such as a boulder exported from a modeling tool
    const FAssetId Boulder = FAssetId::New();
    TArray<FVector> Points;
    for (int32 Ring = 1; Ring < 40; ++Ring)
    {
        const float Polar = FMath::Pi * static_cast<float>(Ring) / 40.0f;
        for (int32 Step = 0; Step < 50; ++Step)
        {
            const float Around = 2.0f * FMath::Pi * static_cast<float>(Step) / 50.0f;
            Points.Add(FVector{FMath::Sin(Polar) * FMath::Cos(Around), FMath::Sin(Polar) * FMath::Sin(Around), FMath::Cos(Polar)} * 100.0f);
        }
    }
    Points.Add({0.0f, 0.0f, 100.0f});
    Points.Add({0.0f, 0.0f, -100.0f});
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    Test.Loader->AddMeshData(Boulder, FPhysics3DTest::MakeMesh(Points));
    Test.MakeGround();
    const MEntity Rock = Test.Make("Rock", {0.0f, 0.0f, 0.0f});
    Rock.Add<FCollider3DComponent>({.Shape = ECollider3DShape::ConvexHull, .Mesh = Boulder});

    // A ball dropped on top rests on the hull, near its top
    const MEntity Ball = Test.Make("Ball", {0.0f, 0.0f, 400.0f});
    Ball.Add<FBody3DComponent>();
    Ball.Add<FCollider3DComponent>({.Radius = 20.0f});
    Test.Step(240);
    CHECK(FPhysics3DTest::GetLocation(Ball).Z > 100.0f);
    CHECK(Test.Physics.IsTouching(Ball, Rock));
    CHECK_FALSE(Test.Physics.GetOutline(Rock).IsEmpty());
}

// A behavior that counts what goes into its entity's sensor, and what leaves
class MPhysics3DTestGate final : public MBehavior
{
public: // Functions
    void OnSetup() override
    {
        FBody3DEvents& Events = GetEntity().FindOrAdd<FBody3DEvents>();
        Events.OnTouchBegin.Add(this, &MPhysics3DTestGate::OnEntered);
        Events.OnTouchEnd.Add(this, &MPhysics3DTestGate::OnLeft);
    }

    void OnEntered(const FTouch3D& Touch)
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
    FVector Normal;
};

TEST_CASE("Behaviors hear touches begin and end: two bodies, and a body that goes through a sensor")
{
    const FPhysics3DTest Test;
    const MEntity Zone = Test.Make("Zone", {200.0f, 0.0f, 0.0f});
    Zone.Add<FCollider3DComponent>({.Radius = 60.0f, .bSensor = true});
    const MEntity Rover = Test.Make("Rover", {0.0f, 0.0f, 0.0f});
    Rover.Add<FBody3DComponent>({.Velocity = {600.0f, 0.0f, 0.0f}});
    Rover.Add<FCollider3DComponent>({.Radius = 20.0f});
    const MEntity Wall = Test.Make("Wall", {800.0f, 0.0f, 0.0f});
    Wall.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {100.0f, 1000.0f, 1000.0f}});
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
    Rover.Edit<FBody3DComponent>().Velocity = {-600.0f, 0.0f, 0.0f};
    Test.Step(10);
    CHECK_FALSE(Test.Physics.IsTouching(Rover, Wall));
    CHECK(Bumper.Left == 2);
}

TEST_CASE("Ray and sphere casts hit the first collider, and overlaps find colliders; both leave out sensors")
{
    const FPhysics3DTest Test;
    const MEntity Ground = Test.MakeGround();
    const MEntity Ball = Test.Make("Ball", {0.0f, 0.0f, 100.0f});
    Ball.Add<FCollider3DComponent>({.Radius = 50.0f});
    const MEntity Zone = Test.Make("Zone", {0.0f, 0.0f, 500.0f});
    Zone.Add<FCollider3DComponent>({.Radius = 50.0f, .bSensor = true});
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
    CHECK(Test.Physics.OverlapBox({500.0f, 0.0f, 0.0f}, {100.0f, 100.0f, 100.0f}, FQuat::Identity()) == TArray<MEntity>{Ground});
}

TEST_CASE("Wheels on a rover's body spin with their motor and drive it forward, and steering turns it right")
{
    const auto Drive = [](bool bSteer)
    {
        const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
        Test.MakeGround();
        const MEntity Rover = Test.Make("Rover", {0.0f, 0.0f, 60.0f});
        Rover.Add<FBody3DComponent>();
        Rover.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {200.0f, 120.0f, 30.0f}, .Density = 200.0f});
        TArray<MEntity> Wheels;
        for (const FVector Place : {FVector{70.0f, 80.0f, -25.0f}, FVector{70.0f, -80.0f, -25.0f}, FVector{-70.0f, 80.0f, -25.0f}, FVector{-70.0f, -80.0f, -25.0f}})
        {
            const MEntity Wheel = Test.Make("Wheel", Place);
            CHECK(Wheel.SetParent(Rover));
            Wheel.Add<FBody3DComponent>();
            Wheel.Add<FCollider3DComponent>({.Radius = 30.0f, .Density = 500.0f, .Friction = 1.0f});
            const bool bFront = Place.X > 0.0f;
            Wheel.Add<FWheel3DComponent>({.MotorSpeed = 360.0f, .MaxMotorTorque = 100.0f, .bSteering = bFront, .SteeringAngle = bSteer && bFront ? 20.0f : 0.0f});
            Wheels.Add(Wheel);
        }
        Test.Step(180);
        struct FResult
        {
            FVector Location;
            FVector Facing;
            float Spin = 0.0f;
            FVector WheelOffset;
        };
        const FTransform Body = Rover.ComputeWorldTransform();
        return FResult{.Location = Body.Location,
            .Facing = Body.Rotation.RotateVector(FVector::Forward()),
            .Spin = Test.Physics.GetWheelSpinSpeed(Wheels[2]),
            .WheelOffset = Wheels[2].Get<FTransformComponent>().Local.Location};
    };

    // Straight on: 360 degrees a second on wheels of 30 cm radius is about 188 cm/s
    const auto Straight = Drive(false);
    CHECK(Straight.Spin == doctest::Approx(360.0f).epsilon(0.05));
    CHECK(Straight.Location.X > 250.0f);
    CHECK(FMath::Abs(Straight.Location.Y) < 10.0f);
    CHECK(Straight.Location.Z > 30.0f);
    CHECK(Straight.Facing.X > 0.99f);

    // The wheel stays where it was put on the rover, within its suspension's travel
    CHECK(Straight.WheelOffset.X == doctest::Approx(-70.0f).epsilon(0.02));
    CHECK(FMath::Abs(Straight.WheelOffset.Z + 25.0f) <= 21.0f);

    const auto Turning = Drive(true);
    CHECK(Turning.Facing.Y > 0.2f);
    CHECK(Turning.Location.Y > 20.0f);
}

TEST_CASE("A wheel's motor torque changes every step without moving where the wheel hangs")
{
    // A rover whose motors push alternately harder and softer, as a brake or a throttle does
    const auto Drive = [](bool bChangeTorque)
    {
        const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
        Test.MakeGround();
        const MEntity Rover = Test.Make("Rover", {0.0f, 0.0f, 60.0f});
        Rover.Add<FBody3DComponent>();
        Rover.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {200.0f, 120.0f, 30.0f}, .Density = 200.0f});
        TArray<MEntity> Wheels;
        for (const FVector Place : {FVector{70.0f, 80.0f, -25.0f}, FVector{70.0f, -80.0f, -25.0f}, FVector{-70.0f, 80.0f, -25.0f}, FVector{-70.0f, -80.0f, -25.0f}})
        {
            const MEntity Wheel = Test.Make("Wheel", Place);
            CHECK(Wheel.SetParent(Rover));
            Wheel.Add<FBody3DComponent>();
            Wheel.Add<FCollider3DComponent>({.Radius = 30.0f, .Density = 500.0f, .Friction = 1.0f});
            Wheel.Add<FWheel3DComponent>({.MotorSpeed = 360.0f, .MaxMotorTorque = 100.0f});
            Wheels.Add(Wheel);
        }
        for (int32 Step = 0; Step < 180; ++Step)
        {
            for (const MEntity Wheel : Wheels)
            {
                Wheel.Edit<FWheel3DComponent>().MaxMotorTorque = bChangeTorque && Step % 2 == 1 ? 120.0f : 100.0f;
            }
            Test.Step();
        }
        return FVector2{FPhysics3DTest::GetLocation(Rover).Z, Wheels[2].Get<FTransformComponent>().Local.Location.Z};
    };

    // The suspension holds the rover at the same height either way: the wheels stay where they were put
    const FVector2 Steady = Drive(false);
    const FVector2 Changing = Drive(true);
    CHECK(Changing.X == doctest::Approx(Steady.X).epsilon(0.02));
    CHECK(FMath::Abs(Changing.Y + 25.0f) <= 21.0f);
}

TEST_CASE("Continuous collision stops a small, fast body at a thin wall")
{
    const FPhysics3DTest Test;
    const MEntity Wall = Test.Make("Wall", {500.0f, 0.0f, 0.0f});
    Wall.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {10.0f, 500.0f, 500.0f}});
    const MEntity Bullet = Test.Make("Bullet", {0.0f, 0.0f, 0.0f});
    Bullet.Add<FBody3DComponent>({.Velocity = {30000.0f, 0.0f, 0.0f}});
    Bullet.Add<FCollider3DComponent>({.Radius = 5.0f});
    Test.Step(10);
    CHECK(FPhysics3DTest::GetLocation(Bullet).X < 500.0f);
}

TEST_CASE("Bodies follow their entities: switched off, destroyed or changed")
{
    const FPhysics3DTest Test;
    const MEntity Rock = Test.Make("Rock", {0.0f, 0.0f, 0.0f});
    Rock.Add<FCollider3DComponent>();
    const MEntity Probe = Test.Make("Probe", {500.0f, 0.0f, 0.0f});
    Probe.Add<FBody3DComponent>({.Velocity = {10.0f, 0.0f, 0.0f}});
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 2);

    // A changed collider makes the body again, where the entity is now, at its speed
    Probe.Add<FCollider3DComponent>({.Radius = 30.0f});
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 2);
    CHECK(Probe.Get<FBody3DComponent>().Velocity.X == doctest::Approx(10.0f));
    CHECK(Test.Physics.OverlapSphere({500.0f, 0.0f, 0.0f}, 1.0f) == TArray<MEntity>{Probe});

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
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const MEntity Ground = Test.MakeGround();
    const MEntity Ball = Test.Make("Ball", {0.0f, 0.0f, 50.0f});
    Ball.Add<FBody3DComponent>();
    Ball.Add<FCollider3DComponent>({.Radius = 50.0f});
    MPhysics3DTestGate& Gate = Ball.AddBehavior<MPhysics3DTestGate>();
    Test.Step(300);
    REQUIRE(Test.Physics.IsTouching(Ball, Ground));
    REQUIRE(Test.Physics.GetTakenCount() == 0);

    // A new damping or friction is taken once; the body still sleeps, so nothing moves after
    Ball.Edit<FBody3DComponent>().LinearDamping = 0.5f;
    Ball.Edit<FCollider3DComponent>().Friction = 0.9f;
    Test.Step();
    CHECK(Test.Physics.GetTakenCount() == 1);
    Test.Step();
    CHECK(Test.Physics.GetTakenCount() == 0);
    CHECK(Gate.Entered == 1);

    // The origin moves under everything: the bodies are not set anywhere, and sleep on
    const FVector Offset{50000.0f, 0.0f, 0.0f};
    for (const MEntity Entity : {Ground, Ball})
    {
        Entity.Edit<FTransformComponent>().Local.Location -= Offset;
    }
    Test.Physics.ShiftOrigin(Offset);
    Test.Step();
    Ball.Edit<FBody3DComponent>().AngularDamping = 0.5f;
    Test.Step();
    Test.Step();
    CHECK(Test.Physics.GetTakenCount() == 0);
    CHECK(Gate.Entered == 1);
    CHECK(Gate.Left == 0);

    // A new radius makes the shape again, on the same body
    Ball.Edit<FCollider3DComponent>().Radius = 60.0f;
    Test.Step(120);
    CHECK(Test.Physics.GetBodyCount() == 2);
    CHECK(FPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(60.0f).epsilon(0.02));
}

TEST_CASE("A body switched from Dynamic to Kinematic stops falling and keeps its speed, and falls again when switched back")
{
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const MEntity Crate = Test.Make("Crate", {0.0f, 0.0f, 1000.0f});
    Crate.Add<FBody3DComponent>({.Velocity = {100.0f, 0.0f, 0.0f}});
    Crate.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box});
    Test.Step(30);
    const float FallSpeed = Crate.Get<FBody3DComponent>().Velocity.Z;
    REQUIRE(FallSpeed < -400.0f);

    Crate.Edit<FBody3DComponent>().Type = EBody3DType::Kinematic;
    Test.Step(30);
    CHECK(Crate.Get<FBody3DComponent>().Velocity.Z == doctest::Approx(FallSpeed).epsilon(0.01));
    CHECK(Crate.Get<FBody3DComponent>().Velocity.X == doctest::Approx(100.0f).epsilon(0.01));
    CHECK(Test.Physics.GetBodyCount() == 1);

    Crate.Edit<FBody3DComponent>().Type = EBody3DType::Dynamic;
    Test.Step(30);
    CHECK(Crate.Get<FBody3DComponent>().Velocity.Z < FallSpeed - 400.0f);
}

TEST_CASE("A kinematic body moved by its transform carries what rests on it; a teleport sets it there")
{
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const MEntity Platform = Test.Make("Platform", {0.0f, 0.0f, -50.0f});
    Platform.Add<FBody3DComponent>({.Type = EBody3DType::Kinematic});
    Platform.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {2000.0f, 2000.0f, 100.0f}, .Friction = 1.0f});
    const MEntity Crate = Test.Make("Crate", {0.0f, 0.0f, 50.0f});
    Crate.Add<FBody3DComponent>();
    Crate.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Friction = 1.0f});
    Test.Step(60);

    // Moved a little each step, it sweeps there: the crate rides along
    for (int32 Index = 0; Index < 60; ++Index)
    {
        Platform.Edit<FTransformComponent>().Local.Location.X += 2.0f;
        Test.Step();
    }
    CHECK(FPhysics3DTest::GetLocation(Platform).X == doctest::Approx(120.0f));
    CHECK(FPhysics3DTest::GetLocation(Crate).X == doctest::Approx(120.0f).epsilon(0.05));

    // Left alone, it stays where it was sent, with the speed gameplay gave it
    Test.Step(30);
    CHECK(FPhysics3DTest::GetLocation(Platform).X == doctest::Approx(120.0f));
    CHECK(Platform.Get<FBody3DComponent>().Velocity.X == doctest::Approx(0.0f));
    CHECK(Test.Physics.OverlapBox({1050.0f, 0.0f, -50.0f}, {50.0f, 50.0f, 50.0f}, FQuat::Identity()) == TArray<MEntity>{Platform});

    // A teleport sets it there: nothing is carried, so the crate stays and falls off
    Platform.Edit<FTransformComponent>().Local.Location.X = 5000.0f;
    Platform.Edit<FTransformComponent>().bTeleport = true;
    Test.Step(30);
    CHECK(FPhysics3DTest::GetLocation(Crate).X == doctest::Approx(120.0f).epsilon(0.05));
    CHECK(FPhysics3DTest::GetLocation(Crate).Z < 0.0f);
}

TEST_CASE("A kinematic child of a moving body follows it, and keeps its place on it")
{
    const FPhysics3DTest Test;
    const MEntity Rover = Test.Make("Rover", {});
    Rover.Add<FBody3DComponent>({.Velocity = {300.0f, 0.0f, 0.0f}, .AngularVelocity = {0.0f, 0.0f, 30.0f}});
    Rover.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {100.0f, 100.0f, 40.0f}});
    const MEntity Mast = Test.Make("Mast", {0.0f, 0.0f, 80.0f});
    REQUIRE(Mast.SetParent(Rover));
    Mast.Add<FBody3DComponent>({.Type = EBody3DType::Kinematic});
    Mast.Add<FCollider3DComponent>({.Radius = 10.0f});
    Test.Step(60);
    CHECK(Mast.Get<FTransformComponent>().Local.Location.Equals({0.0f, 0.0f, 80.0f}, 0.01f));
    const FVector Top = FPhysics3DTest::GetLocation(Rover) + FVector{0.0f, 0.0f, 80.0f};
    CHECK(FPhysics3DTest::GetLocation(Mast).Equals(Top, 0.01f));

    // Its body is where it is, one step behind at most
    CHECK(Test.Physics.OverlapSphere(Top, 12.0f) == TArray<MEntity>{Mast});
}

TEST_CASE("The same scene, changed the same way, gives the same result to the bit")
{
    const auto Run = []()
    {
        FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
        Test.MakeGround();
        const MEntity Paddle = Test.Make("Paddle", {-400.0f, 0.0f, 40.0f});
        Paddle.Add<FBody3DComponent>({.Type = EBody3DType::Kinematic});
        Paddle.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {40.0f, 800.0f, 80.0f}});
        TArray<MEntity> Balls;
        for (int32 Index = 0; Index < 60; ++Index)
        {
            const MEntity Ball = Test.Make("Ball", {static_cast<float>(Index % 6) * 60.0f - 150.0f, static_cast<float>(Index / 6) * 60.0f - 300.0f, 100.0f});
            Ball.Add<FBody3DComponent>();
            Ball.Add<FCollider3DComponent>({.Radius = 25.0f});
            Balls.Add(Ball);
        }
        for (int32 Step = 0; Step < 180; ++Step)
        {
            Paddle.Edit<FTransformComponent>().Local.Location.X += 3.0f;
            if (Step == 30)
            {
                Balls[3].Edit<FBody3DComponent>().LinearDamping = 2.0f;
                Balls[4].Edit<FCollider3DComponent>().Radius = 20.0f;
                Balls[5].SetActive(false);
            }
            if (Step == 60)
            {
                Balls[5].SetActive(true);
                Balls[6].Edit<FBody3DComponent>().Type = EBody3DType::Kinematic;
            }
            Test.Step();
        }
        TArray<FVector> Locations;
        for (const MEntity Ball : Balls)
        {
            Locations.Add(FPhysics3DTest::GetLocation(Ball));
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

TEST_CASE("Shifting the origin keeps bodies, velocities and touches, and bodies far from the physics origin stay exact")
{
    // A ball rests on the ground a kilometer out, and another rolls along it
    const FPhysics3DTest Test({0.0f, 0.0f, -162.0f});
    const FVector Out{100000.0f, 0.0f, 0.0f};
    const MEntity Ground = Test.Make("Ground", Out + FVector{0.0f, 0.0f, -50.0f});
    Ground.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {10000.0f, 10000.0f, 100.0f}});
    const MEntity Ball = Test.Make("Ball", Out + FVector{0.0f, 0.0f, 50.0f});
    Ball.Add<FBody3DComponent>();
    Ball.Add<FCollider3DComponent>({.Radius = 50.0f});
    const MEntity Puck = Test.Make("Puck", Out + FVector{0.0f, 1000.0f, 20.0f});
    Puck.Add<FBody3DComponent>({.Velocity = {100.0f, 0.0f, 0.0f}, .bFixedRotation = true});
    Puck.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {40.0f, 40.0f, 40.0f}, .Friction = 0.0f});
    MPhysics3DTestGate& Gate = Ball.AddBehavior<MPhysics3DTestGate>();
    Test.Step(120);
    REQUIRE(Test.Physics.IsTouching(Ball, Ground));
    const float PuckX = FPhysics3DTest::GetLocation(Puck).X - Out.X;

    // The game moves its origin there: every entity by -Out, and the physics' origin by Out
    for (const MEntity Entity : {Ground, Ball, Puck})
    {
        Entity.Edit<FTransformComponent>().Local.Location -= Out;
    }
    Test.Physics.ShiftOrigin(Out);
    Test.Step(60);
    CHECK(Test.Physics.IsTouching(Ball, Ground));
    CHECK(Gate.Entered == 1);
    CHECK(Gate.Left == 0);
    CHECK(FPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(50.0f).epsilon(0.01));
    CHECK(FMath::Abs(FPhysics3DTest::GetLocation(Ball).X) < 0.1f);
    CHECK(FPhysics3DTest::GetLocation(Puck).X == doctest::Approx(PuckX + 100.0f).epsilon(0.001));
    CHECK(Puck.Get<FBody3DComponent>().Velocity.X == doctest::Approx(100.0f).epsilon(0.001));

    // Ten thousand kilometers from the physics origin, a ball falls and rests as exactly as near it
    for (const MEntity Entity : {Ground, Ball, Puck})
    {
        Entity.Destroy();
    }
    Test.Physics.ShiftOrigin({1000000000.0f, 0.0f, 0.0f});
    const MEntity FarGround = Test.MakeGround();
    const MEntity Far = Test.Make("Far", {0.0f, -1000.0f, 300.0f});
    Far.Add<FBody3DComponent>();
    Far.Add<FCollider3DComponent>({.Radius = 50.0f});
    Test.Step(600);
    CHECK(FPhysics3DTest::GetLocation(Far).Z == doctest::Approx(50.0f).epsilon(0.01));
    CHECK(FMath::Abs(FPhysics3DTest::GetLocation(Far).X) < 0.1f);
    CHECK(Test.Physics.IsTouching(Far, FarGround));
}

TEST_CASE("The physics' debug categories draw 3D lines: colliders from their components, contacts and velocities from the step")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    FPhysics3DDebug::AddCategories(Debug);
    World->AddSubsystem<MPhysics3D>(ETickGroup::Physics);
    const MEntity Wall = World->CreateEntity("Wall");
    Wall.Add<FTransformComponent>();
    Wall.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box});
    const MEntity Zone = World->CreateEntity("Zone");
    Zone.Add<FTransformComponent>();
    Zone.Add<FCollider3DComponent>({.bSensor = true});
    World->RefreshTransforms();
    TArray<FDebugShape> Shapes;
    FPhysics3DDebug::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.IsEmpty());

    Debug.SetShown(FPhysics3DDebug::Colliders, true);
    FPhysics3DDebug::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.Num() == 12);
    Debug.SetShown(FPhysics3DDebug::Triggers, true);
    Shapes.Clear();
    FPhysics3DDebug::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.Num() == 12 + 3 * 24);
    for (const FDebugShape& Shape : Shapes)
    {
        CHECK(Shape.Kind == EDebugShape::Line3D);
    }

    // A moving body draws where it goes
    const MEntity Probe = World->CreateEntity("Probe");
    Probe.Add<FTransformComponent>();
    Probe.Edit<FTransformComponent>().Local.Location = {0.0f, 1000.0f, 0.0f};
    Probe.Add<FBody3DComponent>({.Velocity = {100.0f, 0.0f, 0.0f}});
    Debug.SetShown(FPhysics3DDebug::Velocities, true);
    World->FixedUpdate(1.0f / 60.0f);
    bool bVelocity = false;
    for (const FDebugShape& Shape : Debug.GetShapes())
    {
        bVelocity = bVelocity || (Shape.Kind == EDebugShape::Line3D && Shape.To.X - Shape.From.X == doctest::Approx(25.0f));
    }
    CHECK(bVelocity);
}

TEST_CASE("The physics gives the same result, to the bit, with workers and without")
{
    // A pile of balls falling onto the ground, enough bodies for Box3D to split its work
    const auto Run = [](MJobSystem* Jobs)
    {
        FPhysics3DTest Test({0.0f, 0.0f, -980.0f}, Jobs);
        Test.MakeGround();
        TArray<MEntity> Balls;
        for (int32 Index = 0; Index < 300; ++Index)
        {
            const MEntity Ball = Test.Make("Ball", {static_cast<float>(Index % 10) * 60.0f - 300.0f, static_cast<float>((Index / 10) % 10) * 60.0f - 300.0f, 100.0f + static_cast<float>(Index / 100) * 70.0f});
            Ball.Add<FBody3DComponent>();
            Ball.Add<FCollider3DComponent>({.Radius = 25.0f + static_cast<float>(Index % 3)});
            Balls.Add(Ball);
        }
        Test.Step(120);
        TArray<FVector> Locations;
        for (const MEntity Ball : Balls)
        {
            Locations.Add(FPhysics3DTest::GetLocation(Ball));
        }
        return Locations;
    };
    const TArray<FVector> Alone = Run(nullptr);
    MJobSystem Jobs(3);
    const TArray<FVector> Shared = Run(&Jobs);
    REQUIRE(Alone.Num() == Shared.Num());
    int32 Different = 0;
    for (int32 Index = 0; Index < Alone.Num(); ++Index)
    {
        Different += Alone[Index] == Shared[Index] ? 0 : 1;
    }
    CHECK(Different == 0);
}

TEST_CASE("Benchmark: 20,000 static boxes and 300 falling balls; the take costs what changed, and nothing once all rests")
{
    // Fewer in Debug, whose checks make each entity far slower
    const int32 Statics = ENGINE_BUILD_DEBUG ? 2000 : 20000;
    FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    Test.MakeGround();
    for (int32 Index = 0; Index < Statics; ++Index)
    {
        const MEntity Box = Test.Make("Box", {static_cast<float>(Index % 200) * 200.0f - 20000.0f, static_cast<float>(Index / 200) * 200.0f - 10000.0f, -1000.0f});
        Box.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {100.0f, 100.0f, 100.0f}});
    }
    for (int32 Index = 0; Index < 300; ++Index)
    {
        const MEntity Ball = Test.Make("Ball", {static_cast<float>(Index % 20) * 150.0f - 1500.0f, static_cast<float>(Index / 20) * 150.0f - 1100.0f, 100.0f});
        Ball.Add<FBody3DComponent>();
        Ball.Add<FCollider3DComponent>({.Radius = 25.0f});
    }
    const uint64 Start = FTrace::Now();
    Test.Step();
    const double FirstStep = static_cast<double>(FTrace::Now() - Start) / 1000000.0;
    CHECK(Test.Physics.GetBodyCount() == Statics + 301);

    const double Falling = Test.MeasureZone("Physics3D.Take", 60);
    const double Writing = Test.MeasureZone("Physics3D.Write", 60);
    Test.Step(180);
    const double Resting = Test.MeasureZone("Physics3D.Take", 60);
    CHECK(Test.Physics.GetTakenCount() == 0);
    MESSAGE("First step " << FirstStep << " ms; take while falling " << Falling << " ms, write while settling " << Writing << " ms, take at rest " << Resting << " ms");
}
