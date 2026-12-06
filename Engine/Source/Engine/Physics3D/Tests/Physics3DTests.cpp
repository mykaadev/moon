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

    /** The eight corners of a cube of Half on each side of the origin */
    [[nodiscard]] static TArray<FVector> MakeCorners(float Half)
    {
        TArray<FVector> Corners;
        for (int32 Corner = 0; Corner < 8; ++Corner)
        {
            Corners.Add({(Corner & 1) != 0 ? Half : -Half, (Corner & 2) != 0 ? Half : -Half, (Corner & 4) != 0 ? Half : -Half});
        }
        return Corners;
    }

    /** Points on a ball of Radius in rings about Z, with its poles; with HalfLength, the halves part along X into a capsule */
    [[nodiscard]] static TArray<FVector> MakeBall(float Radius, float HalfLength, int32 Rings = 16, int32 Steps = 32)
    {
        TArray<FVector> Points;
        for (int32 Ring = 1; Ring < Rings; ++Ring)
        {
            const float Polar = FMath::Pi * static_cast<float>(Ring) / static_cast<float>(Rings);
            for (int32 Step = 0; Step < Steps; ++Step)
            {
                const float Around = 2.0f * FMath::Pi * static_cast<float>(Step) / static_cast<float>(Steps);
                const FVector Point = FVector{FMath::Sin(Polar) * FMath::Cos(Around), FMath::Sin(Polar) * FMath::Sin(Around), FMath::Cos(Polar)} * Radius;
                const float Apart = Point.X > 0.001f ? HalfLength : (Point.X < -0.001f ? -HalfLength : 0.0f);
                Points.Add(Point + FVector{Apart, 0.0f, 0.0f});
            }
        }
        Points.Add({0.0f, 0.0f, Radius});
        Points.Add({0.0f, 0.0f, -Radius});
        return Points;
    }

    /** A mesh of closed cubes of Half on each side of each of Centers, their triangles facing out */
    [[nodiscard]] static FMeshData MakeBoxes(const TArray<FVector>& Centers, float Half)
    {
        static constexpr uint32 Faces[] = {0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6, 0, 1, 5, 0, 5, 4, 2, 6, 7, 2, 7, 3, 0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5};
        FMeshData Mesh;
        for (const FVector& Center : Centers)
        {
            const uint32 First = static_cast<uint32>(Mesh.Vertices.Num());
            for (const FVector& Corner : MakeCorners(Half))
            {
                Mesh.Vertices.Add({.Position = Center + Corner});
            }
            for (const uint32 Index : Faces)
            {
                Mesh.Indices.Add(First + Index);
            }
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
    Ball.Add<FBody3DEvents>();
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
    Crate.Add<FBody3DEvents>();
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
    Ball.Add<FBody3DEvents>();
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

    // The debug drawing shows the flat field as a grid at its height, not as its bounds
    MDebugDraw& Debug = Test.World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    FPhysics3DDebug::AddCategories(Debug);
    Debug.SetShown(FPhysics3DDebug::Colliders, true);
    TArray<FDebugShape> Shapes;
    FPhysics3DDebug::AddColliderShapes(Debug, *Test.World, 1.0f, Shapes);
    int32 OnFlat = 0;
    for (const FDebugShape& Shape : Shapes)
    {
        if (FMath::Abs(Shape.From.Y - FPhysics3DTest::GetLocation(FlatField).Y) < 1500.0f && Shape.From.X < 4000.0f)
        {
            ++OnFlat;
            CHECK(Shape.From.Z == doctest::Approx(500.0f).epsilon(0.01));
            CHECK(Shape.To.Z == doctest::Approx(500.0f).epsilon(0.01));
        }
    }
    CHECK(OnFlat == 12);

    // A sensor that reaches into a field notices the ball on it, and leaves the field alone
    const MEntity Zone = Test.Make("Zone", {0.0f, 0.0f, 500.0f});
    Zone.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {400.0f, 400.0f, 400.0f}, .bSensor = true});
    Test.Step(2);
    CHECK(FPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(550.0f).epsilon(0.01));
}

TEST_CASE("A height field has no ground over its image's hole cells, which follow the image's rows and columns")
{
    // A flat 3 by 3 field of 2000 by 2000 cm with one hole: the cell of the top row and the right column
    const FAssetId Holed = FAssetId::New();
    const FPhysics3DTest Test;
    Test.Loader->AddHeightMap(Holed, FGrayImage{.Width = 3, .Height = 3, .Pixels = {32768, 32768, 32768, 32768, 32768, 32768, 32768, 32768, 32768}, .Holes = {0, 1, 0, 0}});
    const MEntity Field = Test.Make("Field", {});
    Field.Add<FCollider3DComponent>({.Shape = ECollider3DShape::HeightField, .Size = {2000.0f, 2000.0f, 0.0f}, .HeightMap = Holed, .HeightRange = {0.0f, 1000.0f}});
    Test.Step();

    // The top row is the back edge (-X) and the right column of cells lies toward -Y
    const auto Hits = [&Test](float X, float Y)
    {
        return Test.Physics.CastRay({X, Y, 5000.0f}, {X, Y, -5000.0f}).IsSet();
    };
    CHECK_FALSE(Hits(-500.0f, -500.0f));
    CHECK(Hits(-500.0f, 500.0f));
    CHECK(Hits(500.0f, -500.0f));
    CHECK(Hits(500.0f, 500.0f));
}

TEST_CASE("An editor's world gives generated entities no bodies, except height fields, the ground made from a scene")
{
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create("Physics3DTests-NoContent").StealValue();
    MAssetLoader Loader(*Registry, nullptr);
    const FAssetId Flat = FAssetId::New();
    Loader.AddHeightMap(Flat, FGrayImage{.Width = 2, .Height = 2, .Pixels = {0, 0, 0, 0}});
    const TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldKind::Edit);
    MPhysics3D& Physics = World->AddSubsystem<MPhysics3D>(ETickGroup::Physics, nullptr, &Loader);
    const auto MakeGenerated = [&World](FVector Location, const FCollider3DComponent& Collider)
    {
        const MEntity Entity = World->CreateEntity("Generated");
        Entity.Add<FGeneratedComponent>();
        Entity.Add<FTransformComponent>().Local.Location = Location;
        Entity.Add<FCollider3DComponent>(Collider);
        return Entity;
    };
    const MEntity Ground = MakeGenerated({}, {.Shape = ECollider3DShape::HeightField, .Size = {2000.0f, 2000.0f, 0.0f}, .HeightMap = Flat, .HeightRange = {0.0f, 100.0f}});
    const MEntity Rock = MakeGenerated({5000.0f, 0.0f, 0.0f}, {.Shape = ECollider3DShape::Box, .Size = {100.0f, 100.0f, 100.0f}});
    World->EditUpdate(1.0f / 60.0f);
    CHECK(Physics.GetShapeCount(Ground) == 1);
    CHECK(Physics.GetShapeCount(Rock) == 0);
    CHECK(Physics.CastRay({0.0f, 0.0f, 1000.0f}, {0.0f, 0.0f, -1000.0f}).IsSet());
}

TEST_CASE("A dynamic body too heavy for single precision is made lighter, and falls; so is a kinematic one made dynamic")
{
    // A box 400 m across at water's density would have an inertia whose determinant overflows a float; capped at 1e36,
    // its inertia M L^2 / 6 is 1e12 kg m^2, so it weighs 1e12 * 6 / 400^2 kg
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const float Capped = 1.0e12f * 6.0f / (400.0f * 400.0f);
    const MEntity Block = Test.Make("Block", {0.0f, 0.0f, 0.0f});
    Block.Add<FBody3DComponent>();
    Block.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {40000.0f, 40000.0f, 40000.0f}});
    const MEntity Platform = Test.Make("Platform", {100000.0f, 0.0f, 0.0f});
    Platform.Add<FBody3DComponent>({.Type = EBody3DType::Kinematic});
    Platform.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {40000.0f, 40000.0f, 40000.0f}});
    Test.Step(1);
    CHECK(Test.Physics.GetMass(Block) == doctest::Approx(Capped).epsilon(0.01));

    Platform.Edit<FBody3DComponent>().Type = EBody3DType::Dynamic;
    Test.Step(30);
    CHECK(Test.Physics.GetMass(Platform) == doctest::Approx(Capped).epsilon(0.01));
    CHECK(Block.Get<FBody3DComponent>().Velocity.Z < -400.0f);
    CHECK(Platform.Get<FBody3DComponent>().Velocity.Z < -400.0f);
}

TEST_CASE("A moving Mesh collider without collision pieces is one hull, which follows the entity's scale")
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
    Rock.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Cube});
    Test.Step(120);
    CHECK(FPhysics3DTest::GetLocation(Rock).Z == doctest::Approx(100.0f).epsilon(0.02));
    CHECK(Test.Physics.GetShapeCount(Rock) == 1);
    CHECK(Test.Physics.GetMass(Rock) == doctest::Approx(8000.0f).epsilon(0.01));

    // A mesh that cannot be read gives no shape, and the body stays
    const MEntity Missing = Test.Make("Missing", {1000.0f, 0.0f, 300.0f});
    Missing.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = FAssetId::New()});
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 3);
    CHECK(Test.Physics.GetShapeCount(Missing) == 0);
}

TEST_CASE("A static Mesh collider without collision pieces collides on the mesh's triangles, and on one hull once it moves")
{
    // Two pillars in one mesh, with a gap between them that a hull would fill
    const FAssetId Pillars = FAssetId::New();
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    Test.Loader->AddMeshData(Pillars, FPhysics3DTest::MakeBoxes({{-200.0f, 0.0f, 50.0f}, {200.0f, 0.0f, 50.0f}}, 50.0f));
    Test.MakeGround();
    const MEntity Gate = Test.Make("Gate", {0.0f, 0.0f, 0.0f});
    Gate.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Pillars});
    const MEntity Through = Test.Make("Through", {0.0f, 0.0f, 300.0f});
    Through.Add<FBody3DComponent>();
    Through.Add<FCollider3DComponent>({.Radius = 20.0f});
    const MEntity OnTop = Test.Make("OnTop", {200.0f, 0.0f, 300.0f});
    OnTop.Add<FBody3DComponent>();
    OnTop.Add<FBody3DEvents>();
    OnTop.Add<FCollider3DComponent>({.Radius = 20.0f});
    Test.Step(120);
    CHECK(FPhysics3DTest::GetLocation(Through).Z == doctest::Approx(20.0f).epsilon(0.05));
    CHECK(FPhysics3DTest::GetLocation(OnTop).Z == doctest::Approx(120.0f).epsilon(0.02));
    CHECK(Test.Physics.IsTouching(OnTop, Gate));

    // Made kinematic, the gate is one hull: a ball dropped in the gap rests on it
    Gate.Add<FBody3DComponent>({.Type = EBody3DType::Kinematic});
    const MEntity Caught = Test.Make("Caught", {0.0f, 0.0f, 300.0f});
    Caught.Add<FBody3DComponent>();
    Caught.Add<FCollider3DComponent>({.Radius = 20.0f});
    Test.Step(120);
    CHECK(FPhysics3DTest::GetLocation(Caught).Z == doctest::Approx(120.0f).epsilon(0.02));
    CHECK(Test.Physics.GetShapeCount(Gate) == 1);
}

TEST_CASE("A Mesh collider takes the art's collision pieces, each placed by its node, and the body weighs their sum")
{
    // A box on the mesh itself, a box on a node 200 cm ahead, and a ball on a node 200 cm behind
    FMeshData Mesh = FPhysics3DTest::MakeBoxes({{0.0f, 0.0f, 0.0f}}, 50.0f);
    Mesh.Nodes.Add({.Name = "COL_Box_Ahead", .Transform = {.Location = {200.0f, 0.0f, 0.0f}, .Rotation = FQuat::Identity()}});
    Mesh.Nodes.Add({.Name = "COL_Sphere_Behind", .Transform = {.Location = {-200.0f, 0.0f, 0.0f}, .Rotation = FQuat::Identity()}});
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Box, .Node = -1, .Points = FPhysics3DTest::MakeCorners(50.0f)});
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Box, .Node = 0, .Points = FPhysics3DTest::MakeCorners(50.0f)});
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Sphere, .Node = 1, .Points = FPhysics3DTest::MakeBall(50.0f, 0.0f)});
    const FAssetId Cart = FAssetId::New();
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    Test.Loader->AddMeshData(Cart, MoveTemp(Mesh));
    Test.MakeGround();
    const MEntity Body = Test.Make("Cart", {0.0f, 0.0f, 300.0f});
    Body.Add<FBody3DComponent>();
    Body.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Cart});
    Test.Step();
    CHECK(Test.Physics.GetShapeCount(Body) == 3);
    const float Ball = 4.0f / 3.0f * FMath::Pi * 0.125f * 1000.0f;
    CHECK(Test.Physics.GetMass(Body) == doctest::Approx(2000.0f + Ball).epsilon(0.01));

    // Each piece is where its node is: rays meet the box ahead and the ball behind, at their tops
    const TOptional<FHit3D> Ahead = Test.Physics.CastRay({200.0f, 0.0f, 1000.0f}, {200.0f, 0.0f, 100.0f});
    const TOptional<FHit3D> Behind = Test.Physics.CastRay({-200.0f, 0.0f, 1000.0f}, {-200.0f, 0.0f, 100.0f});
    REQUIRE(Ahead.IsSet());
    REQUIRE(Behind.IsSet());
    CHECK(Ahead->Point.Z == doctest::Approx(FPhysics3DTest::GetLocation(Body).Z + 50.0f).epsilon(0.01));
    CHECK(Behind->Point.Z == doctest::Approx(FPhysics3DTest::GetLocation(Body).Z + 50.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.CastRay({100.0f, 0.0f, 1000.0f}, {100.0f, 0.0f, 100.0f}).IsSet());
}

TEST_CASE("An entity that draws a part collides on the part alone, in the part's own space: its pieces, else its triangles or hull")
{
    // A body box, and a lid part half a meter up whose box lies 300 cm along its own space, with a small piece 200 cm along it
    const auto MakeLid = [](bool bPieces)
    {
        FMeshData Mesh = FPhysics3DTest::MakeBoxes({{0.0f, 0.0f, 0.0f}, {300.0f, 0.0f, 0.0f}}, 50.0f);
        Mesh.Sections = {{.FirstIndex = 0, .IndexCount = 36}, {.FirstIndex = 36, .IndexCount = 36, .Part = 0}};
        Mesh.Nodes.Add({.Name = "PART_Lid", .Transform = {.Location = {0.0f, 0.0f, 50.0f}, .Rotation = FQuat::Identity()}});
        Mesh.Nodes.Add({.Name = "COL_Box_Lid", .Parent = 0, .Transform = {.Location = {200.0f, 0.0f, 0.0f}, .Rotation = FQuat::Identity()}});
        Mesh.Parts.Add({.Node = 0});
        if (bPieces)
        {
            Mesh.Collision.Add({.Shape = EMeshCollisionShape::Box, .Node = 1, .Part = 0, .Points = FPhysics3DTest::MakeCorners(25.0f)});
        }
        return Mesh;
    };
    const FAssetId Chest = FAssetId::New();
    const FAssetId Crate = FAssetId::New();
    const FPhysics3DTest Test;
    Test.Loader->AddMeshData(Chest, MakeLid(true));
    Test.Loader->AddMeshData(Crate, MakeLid(false));
    const auto Place = [&Test](FStringView Name, FVector Location, FAssetId Mesh, FStringView Part)
    {
        const MEntity Entity = Test.Make(Name, Location);
        Entity.Add<FStaticMeshComponent>({.Mesh = Mesh, .Part = FString(Part)});
        Entity.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh});
        return Entity;
    };
    const MEntity Lid = Place("Lid", {1000.0f, 0.0f, 0.0f}, Chest, "part_lid");
    const MEntity Body = Place("Body", {0.0f, 3000.0f, 0.0f}, Chest, "");
    const MEntity Plain = Place("Plain", {3000.0f, 0.0f, 0.0f}, Crate, "PART_Lid");
    const MEntity Moving = Place("Moving", {6000.0f, 0.0f, 0.0f}, Crate, "PART_Lid");
    Moving.Add<FBody3DComponent>({.Type = EBody3DType::Kinematic});
    const MEntity Missing = Place("Missing", {9000.0f, 0.0f, 0.0f}, Chest, "PART_Hinge");
    Test.Step();

    // The lid's box moves with the entity, where the part's node put it: the entity's place is the part's
    CHECK(Test.Physics.GetShapeCount(Lid) == 1);
    const TOptional<FHit3D> Piece = Test.Physics.CastRay({1200.0f, 0.0f, 1000.0f}, {1200.0f, 0.0f, -1000.0f});
    REQUIRE(Piece.IsSet());
    CHECK(Piece->Point.Z == doctest::Approx(25.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.CastRay({1000.0f, 0.0f, 1000.0f}, {1000.0f, 0.0f, -1000.0f}).IsSet());
    CHECK_FALSE(Test.Physics.CastRay({1300.0f, 0.0f, 1000.0f}, {1300.0f, 0.0f, -1000.0f}).IsSet());

    // The body has no pieces of its own, so it collides on its triangles, the lid's left out
    CHECK(Test.Physics.GetShapeCount(Body) == 1);
    const TOptional<FHit3D> Triangles = Test.Physics.CastRay({0.0f, 3000.0f, 1000.0f}, {0.0f, 3000.0f, -1000.0f});
    REQUIRE(Triangles.IsSet());
    CHECK(Triangles->Point.Z == doctest::Approx(50.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.CastRay({300.0f, 3000.0f, 1000.0f}, {300.0f, 3000.0f, -1000.0f}).IsSet());

    // Without pieces, a part collides on its own triangles in its own space, or as one hull when it moves
    const TOptional<FHit3D> PlainHit = Test.Physics.CastRay({3300.0f, 0.0f, 1000.0f}, {3300.0f, 0.0f, -1000.0f});
    const TOptional<FHit3D> MovingHit = Test.Physics.CastRay({6300.0f, 0.0f, 1000.0f}, {6300.0f, 0.0f, -1000.0f});
    CHECK(Test.Physics.GetShapeCount(Plain) == 1);
    CHECK(Test.Physics.GetShapeCount(Moving) == 1);
    REQUIRE(PlainHit.IsSet());
    REQUIRE(MovingHit.IsSet());
    CHECK(PlainHit->Point.Z == doctest::Approx(50.0f).epsilon(0.01));
    CHECK(MovingHit->Point.Z == doctest::Approx(50.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.CastRay({3000.0f, 0.0f, 1000.0f}, {3000.0f, 0.0f, -1000.0f}).IsSet());
    CHECK_FALSE(Test.Physics.CastRay({6000.0f, 0.0f, 1000.0f}, {6000.0f, 0.0f, -1000.0f}).IsSet());

    // A part the mesh does not have gives no shapes
    CHECK(Test.Physics.GetShapeCount(Missing) == 0);

    // Naming another part, or none, makes the shapes again from what is named now
    Body.Edit<FStaticMeshComponent>().Part = "PART_Lid";
    Test.Step();
    CHECK(Test.Physics.GetShapeCount(Body) == 1);
    const TOptional<FHit3D> Switched = Test.Physics.CastRay({200.0f, 3000.0f, 1000.0f}, {200.0f, 3000.0f, -1000.0f});
    REQUIRE(Switched.IsSet());
    CHECK(Switched->Point.Z == doctest::Approx(25.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.CastRay({0.0f, 3000.0f, 1000.0f}, {0.0f, 3000.0f, -1000.0f}).IsSet());
    Body.Edit<FStaticMeshComponent>().Part.Clear();
    Test.Step();
    CHECK(Test.Physics.CastRay({0.0f, 3000.0f, 1000.0f}, {0.0f, 3000.0f, -1000.0f}).IsSet());
    CHECK_FALSE(Test.Physics.CastRay({200.0f, 3000.0f, 1000.0f}, {200.0f, 3000.0f, -1000.0f}).IsSet());
}

TEST_CASE("The debug drawing shows a mesh's collision: the art's pieces, or else the triangles or the one hull made, dimmer")
{
    FMeshData Pieces = FPhysics3DTest::MakeBoxes({{0.0f, 0.0f, 0.0f}}, 50.0f);
    Pieces.Nodes.Add({.Name = "COL_Sphere_Behind", .Transform = {.Location = {-200.0f, 0.0f, 0.0f}, .Rotation = FQuat::Identity()}});
    Pieces.Collision.Add({.Shape = EMeshCollisionShape::Box, .Node = -1, .Points = FPhysics3DTest::MakeCorners(50.0f)});
    Pieces.Collision.Add({.Shape = EMeshCollisionShape::Sphere, .Node = 0, .Points = FPhysics3DTest::MakeBall(50.0f, 0.0f)});
    const FAssetId Cube = FAssetId::New();
    const FAssetId Cart = FAssetId::New();
    const FPhysics3DTest Test;
    Test.Loader->AddMeshData(Cube, FPhysics3DTest::MakeBoxes({{0.0f, 0.0f, 0.0f}}, 50.0f));
    Test.Loader->AddMeshData(Cart, MoveTemp(Pieces));
    const MEntity Still = Test.Make("Still", {0.0f, 0.0f, 0.0f});
    Still.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Cube});
    const MEntity Moving = Test.Make("Moving", {0.0f, 1000.0f, 0.0f});
    Moving.Add<FBody3DComponent>({.Type = EBody3DType::Kinematic});
    Moving.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Cube});
    const MEntity Authored = Test.Make("Authored", {0.0f, 2000.0f, 0.0f});
    Authored.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Cart});
    Test.Step();
    const FColor Color = FColor::White();
    const auto Draw = [&Test, Color](MEntity Entity)
    {
        TArray<FDebugShape> Shapes;
        FPhysics3DDebug::AddMeshCollision(Test.Physics, Entity, Entity.Get<FTransformComponent>().World, Color, Shapes);
        return Shapes;
    };

    // A static body's twelve triangles and a moving body's hull of twelve edges, both dimmer; the box and ball of the art, in full
    const TArray<FDebugShape> Triangles = Draw(Still);
    const TArray<FDebugShape> Hull = Draw(Moving);
    const TArray<FDebugShape> Art = Draw(Authored);
    CHECK(Triangles.Num() == 36);
    CHECK(Hull.Num() == 12);
    CHECK(Art.Num() == 12 + 3 * 24);
    REQUIRE_FALSE(Triangles.IsEmpty());
    REQUIRE_FALSE(Hull.IsEmpty());
    REQUIRE_FALSE(Art.IsEmpty());
    CHECK(Triangles[0].Color.R < 255);
    CHECK(Hull[0].Color.R < 255);
    CHECK(Art[0].Color == Color);
    for (const FDebugShape& Shape : Hull)
    {
        CHECK(FMath::Abs(Shape.From.Y - 1000.0f) <= 50.01f);
    }
}

TEST_CASE("Round collision pieces are fitted as balls and capsules; a piece that is not round is its hull")
{
    // A capsule of radius 25 along X, 100 cm between its ends' centers; a ball piece made of a cube's corners
    FMeshData Capsule;
    Capsule.Collision.Add({.Shape = EMeshCollisionShape::Capsule, .Points = FPhysics3DTest::MakeBall(25.0f, 50.0f)});
    FMeshData Cube;
    Cube.Collision.Add({.Shape = EMeshCollisionShape::Sphere, .Points = FPhysics3DTest::MakeCorners(50.0f)});
    const FAssetId CapsuleId = FAssetId::New();
    const FAssetId CubeId = FAssetId::New();
    const FPhysics3DTest Test;
    Test.Loader->AddMeshData(CapsuleId, MoveTemp(Capsule));
    Test.Loader->AddMeshData(CubeId, MoveTemp(Cube));
    const MEntity Pill = Test.Make("Pill", {0.0f, 0.0f, 0.0f});
    Pill.Add<FBody3DComponent>();
    Pill.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = CapsuleId});
    const MEntity Block = Test.Make("Block", {1000.0f, 0.0f, 0.0f});
    Block.Add<FBody3DComponent>();
    Block.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = CubeId});
    Test.Step();
    const float CapsuleVolume = FMath::Pi * 0.0625f * 1.0f + 4.0f / 3.0f * FMath::Pi * 0.015625f;
    CHECK(Test.Physics.GetMass(Pill) == doctest::Approx(CapsuleVolume * 1000.0f).epsilon(0.01));
    CHECK(Test.Physics.GetMass(Block) == doctest::Approx(1000.0f).epsilon(0.01));

    // A ray along the capsule's side meets it at its radius, and one past its end misses
    const TOptional<FHit3D> Side = Test.Physics.CastRay({40.0f, 0.0f, 500.0f}, {40.0f, 0.0f, -500.0f});
    REQUIRE(Side.IsSet());
    CHECK(Side->Point.Z == doctest::Approx(25.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.CastRay({80.0f, 0.0f, 500.0f}, {80.0f, 0.0f, -500.0f}).IsSet());
}

TEST_CASE("A mesh's collision follows the entity's scale: hulls on every axis, balls at the smallest")
{
    FMeshData Mesh;
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Box, .Points = FPhysics3DTest::MakeCorners(50.0f)});
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Sphere, .Points = FPhysics3DTest::MakeBall(50.0f, 0.0f)});
    const FAssetId Pieces = FAssetId::New();
    const FPhysics3DTest Test;
    Test.Loader->AddMeshData(Pieces, MoveTemp(Mesh));
    const MEntity Even = Test.Make("Even", {0.0f, 0.0f, 0.0f});
    Even.Edit<FTransformComponent>().Local.Scale = {2.0f, 2.0f, 2.0f};
    Even.Add<FBody3DComponent>();
    Even.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Pieces});
    const MEntity Long = Test.Make("Long", {1000.0f, 0.0f, 0.0f});
    Long.Edit<FTransformComponent>().Local.Scale = {2.0f, 1.0f, 1.0f};
    Long.Add<FBody3DComponent>();
    Long.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Pieces});
    Test.Step();
    const float Ball = 4.0f / 3.0f * FMath::Pi * 0.125f * 1000.0f;
    CHECK(Test.Physics.GetMass(Even) == doctest::Approx(8.0f * (1000.0f + Ball)).epsilon(0.01));
    CHECK(Test.Physics.GetMass(Long) == doctest::Approx(2000.0f + Ball).epsilon(0.01));

    // A new scale makes the shapes again
    Long.Edit<FTransformComponent>().Local.Scale = {1.0f, 1.0f, 1.0f};
    Test.Step();
    CHECK(Test.Physics.GetMass(Long) == doctest::Approx(1000.0f + Ball).epsilon(0.01));
}

TEST_CASE("Boxes, balls, capsules and height fields follow the entity's scale, and a new scale makes them again in place")
{
    const FAssetId Flat = FAssetId::New();
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    Test.Loader->AddHeightMap(Flat, FGrayImage{.Width = 2, .Height = 2, .Pixels = {65535, 65535, 65535, 65535}});

    // A 1 m box stretched 3 times along X, a ball and a capsule twice as big, each moved by its scaled offset
    const MEntity Box = Test.Make("Box", {0.0f, 0.0f, 0.0f});
    Box.Edit<FTransformComponent>().Local.Scale = {3.0f, 1.0f, 1.0f};
    Box.Add<FBody3DComponent>();
    Box.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {100.0f, 100.0f, 100.0f}});
    const MEntity Ball = Test.Make("Ball", {0.0f, 1000.0f, 0.0f});
    Ball.Edit<FTransformComponent>().Local.Scale = {2.0f, 2.0f, 2.0f};
    Ball.Add<FBody3DComponent>({.GravityScale = 0.0f});
    Ball.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Sphere, .Radius = 50.0f, .Offset = {0.0f, 0.0f, 100.0f}});
    const MEntity Capsule = Test.Make("Capsule", {0.0f, 2000.0f, 0.0f});
    Capsule.Edit<FTransformComponent>().Local.Scale = {2.0f, 2.0f, 2.0f};
    Capsule.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Capsule, .Radius = 25.0f, .Height = 200.0f});

    // A field of 10 by 10 m and 1 m high, scaled to 20 by 20 m and 3 m high
    const MEntity Field = Test.Make("Field", {0.0f, 5000.0f, 0.0f});
    Field.Edit<FTransformComponent>().Local.Scale = {2.0f, 2.0f, 3.0f};
    Field.Add<FCollider3DComponent>({.Shape = ECollider3DShape::HeightField, .Size = {1000.0f, 1000.0f, 0.0f}, .HeightMap = Flat, .HeightRange = {0.0f, 100.0f}});
    Test.Step();
    const float Cube = 1000.0f;
    CHECK(Test.Physics.GetMass(Box) == doctest::Approx(3.0f * Cube).epsilon(0.01));
    CHECK(Test.Physics.GetMass(Ball) == doctest::Approx(8.0f * 4.0f / 3.0f * FMath::Pi * 0.125f * 1000.0f).epsilon(0.01));
    const auto HitX = [&Test](float Y, float Z)
    {
        const TOptional<FHit3D> Hit = Test.Physics.CastRay({-1000.0f, Y, Z}, {1000.0f, Y, Z});
        return Hit.IsSet() ? Hit->Point.X : 0.0f;
    };
    CHECK(HitX(0.0f, 0.0f) == doctest::Approx(-150.0f).epsilon(0.01));
    CHECK(HitX(1000.0f, 200.0f) == doctest::Approx(-100.0f).epsilon(0.01));
    CHECK(HitX(2000.0f, 0.0f) == doctest::Approx(-50.0f).epsilon(0.01));
    const auto HitZ = [&Test](float X, float Y)
    {
        const TOptional<FHit3D> Hit = Test.Physics.CastRay({X, Y, 2000.0f}, {X, Y, -2000.0f});
        return Hit.IsSet() ? Hit->Point.Z : -1.0f;
    };
    CHECK(HitZ(900.0f, 5000.0f) == doctest::Approx(300.0f).epsilon(0.01));
    CHECK(HitZ(1100.0f, 5000.0f) == doctest::Approx(-1.0f));

    // A new scale makes the shapes again on the same body; the field's body is made again where its new corner is
    Box.Edit<FTransformComponent>().Local.Scale = {1.0f, 1.0f, 1.0f};
    Field.Edit<FTransformComponent>().Local.Scale = {1.0f, 1.0f, 1.0f};
    Test.Step();
    CHECK(Test.Physics.GetMass(Box) == doctest::Approx(Cube).epsilon(0.01));
    CHECK(HitZ(400.0f, 5000.0f) == doctest::Approx(100.0f).epsilon(0.01));
    CHECK(HitZ(600.0f, 5000.0f) == doctest::Approx(-1.0f));

    // The debug drawing follows the scale: the capsule is drawn 50 cm around its axis, not 25
    MDebugDraw& Debug = Test.World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    FPhysics3DDebug::AddCategories(Debug);
    Debug.SetShown(FPhysics3DDebug::Colliders, true);
    TArray<FDebugShape> Shapes;
    FPhysics3DDebug::AddColliderShapes(Debug, *Test.World, 1.0f, Shapes);
    float Widest = 0.0f;
    for (const FDebugShape& Shape : Shapes)
    {
        if (FMath::Abs(Shape.From.Y - 2000.0f) < 200.0f)
        {
            Widest = FMath::Max(Widest, FMath::Abs(Shape.From.Y - 2000.0f));
        }
    }
    CHECK(Widest == doctest::Approx(50.0f).epsilon(0.01));
}

TEST_CASE("A Mesh collider without a mesh of its own uses the entity's Static Mesh, and follows it when it changes")
{
    const FAssetId Small = FAssetId::New();
    const FAssetId Large = FAssetId::New();
    const FPhysics3DTest Test;
    const TArray<FVector> SmallCorners = FPhysics3DTest::MakeCorners(50.0f);
    const TArray<FVector> LargeCorners = FPhysics3DTest::MakeCorners(100.0f);
    Test.Loader->AddMeshData(Small, FPhysics3DTest::MakeMesh(SmallCorners));
    Test.Loader->AddMeshData(Large, FPhysics3DTest::MakeMesh(LargeCorners));
    const MEntity Crate = Test.Make("Crate", {0.0f, 0.0f, 0.0f});
    Crate.Add<FStaticMeshComponent>().Mesh = Small;
    Crate.Add<FBody3DComponent>();
    Crate.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh});
    Test.Step();
    CHECK(Test.Physics.GetMass(Crate) == doctest::Approx(1000.0f).epsilon(0.01));
    Crate.Edit<FStaticMeshComponent>().Mesh = Large;
    Test.Step();
    CHECK(Test.Physics.GetMass(Crate) == doctest::Approx(8000.0f).epsilon(0.01));
}

TEST_CASE("A mesh's collision is made again when the loader has a new copy of the mesh, for every body that uses it")
{
    const FAssetId Rock = FAssetId::New();
    const FPhysics3DTest Test;
    Test.Loader->AddMeshData(Rock, FPhysics3DTest::MakeBoxes({{0.0f, 0.0f, 0.0f}}, 50.0f));
    const MEntity Before = Test.Make("Before", {0.0f, 0.0f, 0.0f});
    Before.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Rock});
    Test.Step();
    const TOptional<FHit3D> Small = Test.Physics.CastRay({0.0f, 0.0f, 1000.0f}, {0.0f, 0.0f, -1000.0f});
    REQUIRE(Small.IsSet());
    CHECK(Small->Point.Z == doctest::Approx(50.0f).epsilon(0.001));

    // The mesh grows to twice the size: the collider made before and one made now both take it
    Test.Loader->AddMeshData(Rock, FPhysics3DTest::MakeBoxes({{0.0f, 0.0f, 0.0f}}, 100.0f));
    const MEntity After = Test.Make("After", {1000.0f, 0.0f, 0.0f});
    After.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Rock});
    Test.Step();
    for (const float X : {0.0f, 1000.0f})
    {
        const TOptional<FHit3D> Large = Test.Physics.CastRay({X, 0.0f, 1000.0f}, {X, 0.0f, -1000.0f});
        REQUIRE(Large.IsSet());
        CHECK(Large->Point.Z == doctest::Approx(100.0f).epsilon(0.001));
    }
}

TEST_CASE("A hull of a round mesh with many points keeps fewer corners, and rests on the ground")
{
    // A ball of 50 cm from rings of points: its full hull has more edges than one hull may hold
    const FAssetId Ball = FAssetId::New();
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const TArray<FVector> Points = FPhysics3DTest::MakeBall(50.0f, 0.0f, 20, 30);
    Test.Loader->AddMeshData(Ball, FPhysics3DTest::MakeMesh(Points));
    Test.MakeGround();
    const MEntity Rock = Test.Make("Rock", {0.0f, 0.0f, 200.0f});
    Rock.Add<FBody3DComponent>();
    Rock.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Ball});
    Test.Step(180);

    // Its corners are points of the ball, so it rests a little lower than the ball would
    CHECK(Test.Physics.GetShapeCount(Rock) == 1);
    CHECK(FPhysics3DTest::GetLocation(Rock).Z > 40.0f);
    CHECK(FPhysics3DTest::GetLocation(Rock).Z < 51.0f);
}

TEST_CASE("A hull of a rounded mesh of thousands of points keeps a shape")
{
    // A ball of 2,000 points, such as a boulder exported from a modeling tool, on a kinematic body, which takes a hull
    const FAssetId Boulder = FAssetId::New();
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const TArray<FVector> Points = FPhysics3DTest::MakeBall(100.0f, 0.0f, 40, 50);
    Test.Loader->AddMeshData(Boulder, FPhysics3DTest::MakeMesh(Points));
    Test.MakeGround();
    const MEntity Rock = Test.Make("Rock", {0.0f, 0.0f, 0.0f});
    Rock.Add<FBody3DComponent>({.Type = EBody3DType::Kinematic});
    Rock.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Boulder});

    // A ball dropped on top rests on the hull, near its top
    const MEntity Ball = Test.Make("Ball", {0.0f, 0.0f, 400.0f});
    Ball.Add<FBody3DComponent>();
    Ball.Add<FBody3DEvents>();
    Ball.Add<FCollider3DComponent>({.Radius = 20.0f});
    Test.Step(240);
    CHECK(FPhysics3DTest::GetLocation(Ball).Z > 100.0f);
    CHECK(Test.Physics.IsTouching(Ball, Rock));
    CHECK(Test.Physics.GetShapeCount(Rock) == 1);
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

TEST_CASE("A body of several shapes begins and stops touching once, however many of its shapes touch")
{
    // Two boxes and a ball, all resting on the ground at once
    FMeshData Mesh = FPhysics3DTest::MakeBoxes({{0.0f, 0.0f, 0.0f}}, 50.0f);
    Mesh.Nodes.Add({.Name = "COL_Box_Ahead", .Transform = {.Location = {200.0f, 0.0f, 0.0f}, .Rotation = FQuat::Identity()}});
    Mesh.Nodes.Add({.Name = "COL_Sphere_Behind", .Transform = {.Location = {-200.0f, 0.0f, 0.0f}, .Rotation = FQuat::Identity()}});
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Box, .Node = -1, .Points = FPhysics3DTest::MakeCorners(50.0f)});
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Box, .Node = 0, .Points = FPhysics3DTest::MakeCorners(50.0f)});
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Sphere, .Node = 1, .Points = FPhysics3DTest::MakeBall(50.0f, 0.0f)});
    const FAssetId Cart = FAssetId::New();
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    Test.Loader->AddMeshData(Cart, MoveTemp(Mesh));
    const MEntity Ground = Test.MakeGround();
    const MEntity Body = Test.Make("Cart", {0.0f, 0.0f, 100.0f});
    Body.Add<FBody3DComponent>();
    Body.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Cart});
    MPhysics3DTestGate& Bumper = Body.AddBehavior<MPhysics3DTestGate>();
    Test.Step(60);
    CHECK(Test.Physics.GetShapeCount(Body) == 3);
    CHECK(Test.Physics.IsTouching(Body, Ground));
    CHECK(Bumper.Entered == 1);
    CHECK(Bumper.Visitor == Ground);
    CHECK(Test.Physics.GetTouching(Ground) == TArray<MEntity>{Body});

    // Lifted off the ground while asleep, it wakes, falls and stops touching once
    FTransformComponent& Transform = Body.Edit<FTransformComponent>();
    Transform.Local.Location.Z = 1000.0f;
    Transform.bTeleport = true;
    Test.Step(2);
    CHECK(FPhysics3DTest::GetLocation(Body).Z < 1000.0f);
    CHECK_FALSE(Test.Physics.IsTouching(Body, Ground));
    CHECK(Bumper.Left == 1);
}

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

TEST_CASE("A body switched off in a sensor leaves it, and one whose shape is made again inside stays without new events")
{
    const FPhysics3DTest Test;
    const MEntity Zone = Test.Make("Zone", {});
    Zone.Add<FCollider3DComponent>({.Radius = 100.0f, .bSensor = true});
    const MEntity Ball = Test.Make("Ball", {});
    Ball.Add<FBody3DComponent>();
    Ball.Add<FCollider3DComponent>({.Radius = 20.0f});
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
    Ball.Edit<FCollider3DComponent>().Radius = 30.0f;
    Test.Step(2);
    CHECK(Gate.Entered == 2);
    CHECK(Gate.Left == 1);
    CHECK(Test.Physics.IsTouching(Zone, Ball));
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

TEST_CASE("Casts and overlaps meet only the layers they ask for, and a layer changed in place moves its shapes")
{
    const FPhysics3DTest Test;
    const MEntity Ground = Test.MakeGround();
    const MEntity Rover = Test.Make("Rover", {0.0f, 0.0f, 100.0f});
    Rover.Add<FCollider3DComponent>({.Radius = 50.0f, .Layer = "Vehicle"});
    Test.Step();
    CHECK(Test.Physics.GetLayerMask("Default") == 1);
    CHECK(Test.Physics.GetLayerMask("Vehicle") == 2);
    CHECK(Test.Physics.GetLayerMask("Debris") == 0);

    // Every layer meets the rover first; leaving Vehicle out meets the ground under it
    const uint64 Solid = MPhysics3D::AllLayers & ~Test.Physics.GetLayerMask("Vehicle");
    const TOptional<FHit3D> Hit = Test.Physics.CastRay({0.0f, 0.0f, 1000.0f}, {0.0f, 0.0f, -1000.0f});
    REQUIRE(Hit.IsSet());
    CHECK(Hit->Entity == Rover);
    const TOptional<FHit3D> Past = Test.Physics.CastSphere({0.0f, 0.0f, 1000.0f}, {0.0f, 0.0f, -1000.0f}, 20.0f, {}, Solid);
    REQUIRE(Past.IsSet());
    CHECK(Past->Entity == Ground);
    CHECK(Test.Physics.OverlapSphere({0.0f, 0.0f, 100.0f}, 10.0f, Solid).IsEmpty());
    CHECK(Test.Physics.OverlapBox({0.0f, 0.0f, 100.0f}, {20.0f, 20.0f, 20.0f}, FQuat::Identity(), Test.Physics.GetLayerMask("Vehicle")) == TArray<MEntity>{Rover});

    // Back on Default, the same body is met again
    Rover.Edit<FCollider3DComponent>().Layer = "Default";
    Test.Step();
    const TOptional<FHit3D> Again = Test.Physics.CastRay({0.0f, 0.0f, 1000.0f}, {0.0f, 0.0f, -1000.0f}, {}, Solid);
    REQUIRE(Again.IsSet());
    CHECK(Again->Entity == Rover);
}

TEST_CASE("Only colliders give layers their bits: a query of a name no collider uses meets nothing, and the 65th name shares Default")
{
    const FPhysics3DTest Test;
    for (int32 Layer = 1; Layer <= MPhysics3D::MaxLayers; ++Layer)
    {
        const MEntity Entity = Test.Make("Ball", {static_cast<float>(Layer) * 200.0f, 0.0f, 0.0f});
        Entity.Add<FCollider3DComponent>({.Radius = 50.0f, .Layer = FString::Format("Layer{}", Layer)});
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

TEST_CASE("Only bodies with Body 3D Events report touches, from the middle of where they touch; one that starts listening hears those it is in")
{
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const MEntity Ground = Test.MakeGround();
    const MEntity Crate = Test.Make("Crate", {300.0f, 0.0f, 100.0f});
    Crate.Add<FBody3DComponent>();
    Crate.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {100.0f, 100.0f, 100.0f}});
    Crate.Add<FBody3DEvents>();
    const MEntity Ball = Test.Make("Ball", {-300.0f, 0.0f, 100.0f});
    Ball.Add<FBody3DComponent>();
    Ball.Add<FCollider3DComponent>({.Radius = 50.0f});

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
    Ball.Add<FBody3DEvents>();
    Test.Step(2);
    CHECK(Test.Physics.IsTouching(Ball, Ground));
    CHECK(Test.Physics.GetTouching(Ground).Num() == 2);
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

TEST_CASE("A sleeping kinematic body moved too slowly to wake still goes where it is sent")
{
    const FPhysics3DTest Test;
    const MEntity Lift = Test.Make("Lift", {0.0f, 0.0f, -5.0f});
    Lift.Add<FBody3DComponent>({.Type = EBody3DType::Kinematic});
    Lift.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {200.0f, 200.0f, 10.0f}});
    Test.Step(120);

    // Half a millimeter a step is below the speed that wakes a body
    for (int32 Index = 0; Index < 100; ++Index)
    {
        Lift.Edit<FTransformComponent>().Local.Location.Z += 0.05f;
        Test.Step();
    }
    const TOptional<FHit3D> Top = Test.Physics.CastRay({0.0f, 0.0f, 100.0f}, {0.0f, 0.0f, -100.0f});
    REQUIRE(Top.IsSet());
    CHECK(Top->Point.Z == doctest::Approx(5.0f).epsilon(0.02));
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

TEST_CASE("A hinge to the world swings about its axis and keeps its pivot; limits stop it, and a motor turns it")
{
    // An arm 100 cm long, out along forward from its pivot, hinged about the right axis
    const auto MakeArm = [](const FPhysics3DTest& Test, const FJoint3DComponent& Joint)
    {
        const MEntity Arm = Test.Make("Arm", {0.0f, 0.0f, 300.0f});
        Arm.Add<FBody3DComponent>();
        Arm.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {100.0f, 10.0f, 10.0f}, .Offset = {50.0f, 0.0f, 0.0f}});
        Arm.Add<FJoint3DComponent>(Joint);
        return Arm;
    };

    // Free: it swings down, and its pivot stays where it was
    {
        const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
        const MEntity Arm = MakeArm(Test, {.Axis = FVector::Right()});
        Test.Step(30);
        const FTransform Placed = Arm.ComputeWorldTransform();
        CHECK((Placed.Location - FVector{0.0f, 0.0f, 300.0f}).Length() < 1.0f);
        CHECK(Placed.Rotation.RotateVector(FVector::Forward()).Z < -0.5f);
    }

    // Limited to 30 degrees down, it stops there
    {
        const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
        const MEntity Arm = MakeArm(Test, {.Axis = FVector::Right(), .bLimited = true, .LowerAngle = -30.0f, .UpperAngle = 30.0f});
        Test.Step(120);
        const float Down = FMath::RadiansToDegrees(FMath::Asin(-Arm.ComputeWorldTransform().Rotation.RotateVector(FVector::Forward()).Z));
        CHECK(Down == doctest::Approx(30.0f).epsilon(0.08));
    }

    // Without gravity, a motor of 90 degrees a second about up turns forward toward right in a second
    {
        const FPhysics3DTest Test;
        const MEntity Arm = MakeArm(Test, {.Axis = FVector::Up(), .MotorSpeed = 90.0f, .MaxMotorTorque = 1000.0f});
        Test.Step(60);
        const FTransform Placed = Arm.ComputeWorldTransform();
        CHECK(Placed.Rotation.RotateVector(FVector::Forward()).Y > 0.98f);
        CHECK((Placed.Location - FVector{0.0f, 0.0f, 300.0f}).Length() < 1.0f);

        // A new speed turns it back, on the same joint
        Arm.Edit<FJoint3DComponent>().MotorSpeed = -90.0f;
        Test.Step(60);
        CHECK(Arm.ComputeWorldTransform().Rotation.RotateVector(FVector::Forward()).X > 0.98f);
    }
}

TEST_CASE("A hinge's axis and limits are in the entity's own frame, under a turned parent")
{
    // A static base turned a quarter about up; the arm on it points along the base's forward, hinged about the base's right
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const MEntity Base = Test.Make("Base", {0.0f, 0.0f, 300.0f});
    Base.Edit<FTransformComponent>().Local.Rotation = FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(90.0f));
    Base.Add<FCollider3DComponent>({.Radius = 5.0f});
    const MEntity Arm = Test.Make("Arm", {});
    CHECK(Arm.SetParent(Base));
    Arm.Add<FBody3DComponent>();
    Arm.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {100.0f, 10.0f, 10.0f}, .Offset = {50.0f, 0.0f, 0.0f}});
    Arm.Add<FJoint3DComponent>({.Axis = FVector::Right(), .bLimited = true, .LowerAngle = -30.0f, .UpperAngle = 30.0f});
    Test.Step(120);

    // It stops 30 degrees down, still in the plane of the base's forward, with its pivot in place
    const FTransform Placed = Arm.ComputeWorldTransform();
    const FVector Ahead = Placed.Rotation.RotateVector(FVector::Forward());
    const FVector BaseAhead = Base.ComputeWorldTransform().Rotation.RotateVector(FVector::Forward());
    CHECK(FMath::RadiansToDegrees(FMath::Asin(-Ahead.Z)) == doctest::Approx(30.0f).epsilon(0.08));
    CHECK(FVector::DotProduct(FVector{Ahead.X, Ahead.Y, 0.0f}.GetSafeNormal(), BaseAhead) > 0.99f);
    CHECK((Placed.Location - FVector{0.0f, 0.0f, 300.0f}).Length() < 1.0f);
}

TEST_CASE("A fixed joint holds a body on its parent's body, or on another entity's, and lets go when it goes")
{
    // On the parent's moving body, the child keeps its place on the parent
    {
        const FPhysics3DTest Test;
        const MEntity Cart = Test.Make("Cart", {});
        Cart.Add<FBody3DComponent>({.Velocity = {100.0f, 0.0f, 50.0f}});
        Cart.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box});
        const MEntity Load = Test.Make("Load", {0.0f, 0.0f, 100.0f});
        CHECK(Load.SetParent(Cart));
        Load.Add<FBody3DComponent>({.Velocity = {100.0f, 0.0f, 50.0f}});
        Load.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {50.0f, 50.0f, 50.0f}});
        Load.Add<FJoint3DComponent>({.Type = EJoint3DType::Fixed});
        Test.Step(60);
        CHECK(FPhysics3DTest::GetLocation(Cart).X > 90.0f);
        CHECK((Load.Get<FTransformComponent>().Local.Location - FVector{0.0f, 0.0f, 100.0f}).Length() < 1.0f);
    }

    // On a post that Other names, under gravity: the sign hangs where it was put, until the post goes
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const MEntity Post = Test.Make("Post", {0.0f, 0.0f, 200.0f});
    Post.SetId(FEntityId::New());
    Post.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {10.0f, 10.0f, 400.0f}});
    const MEntity Sign = Test.Make("Sign", {30.0f, 0.0f, 300.0f});
    Sign.Add<FBody3DComponent>();
    Sign.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {40.0f, 4.0f, 30.0f}});
    Sign.Add<FJoint3DComponent>({.Type = EJoint3DType::Fixed, .Other = FEntityRef::To(Post)});
    Test.Step(60);
    CHECK((FPhysics3DTest::GetLocation(Sign) - FVector{30.0f, 0.0f, 300.0f}).Length() < 1.0f);
    Post.Destroy();
    Test.Step(30);
    CHECK(FPhysics3DTest::GetLocation(Sign).Z < 250.0f);
}

TEST_CASE("A joint whose other entity has no body yet waits, and holds once that entity gets one")
{
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const MEntity Post = Test.Make("Post", {0.0f, 0.0f, 200.0f});
    Post.SetId(FEntityId::New());
    const MEntity Sign = Test.Make("Sign", {30.0f, 0.0f, 300.0f});
    Sign.Add<FBody3DComponent>();
    Sign.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {40.0f, 4.0f, 30.0f}});
    Sign.Add<FJoint3DComponent>({.Type = EJoint3DType::Fixed, .Other = FEntityRef::To(Post)});
    Test.Step(10);
    CHECK(FPhysics3DTest::GetLocation(Sign).Z < 295.0f);

    // Given a body, the post holds the sign near where it was then, without the sign being touched
    Post.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {10.0f, 10.0f, 400.0f}});
    Test.Step(30);
    const FVector Held = FPhysics3DTest::GetLocation(Sign);
    Test.Step(30);
    CHECK(Held.Z > 250.0f);
    CHECK((FPhysics3DTest::GetLocation(Sign) - Held).Length() < 1.0f);
}

TEST_CASE("A joint follows its component: removed, the body falls; a new type makes it again; a parent's new body takes it over")
{
    const FPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const MEntity Holder = Test.Make("Holder", {0.0f, 0.0f, 500.0f});
    const MEntity Lamp = Test.Make("Lamp", {0.0f, 0.0f, -50.0f});
    CHECK(Lamp.SetParent(Holder));
    Lamp.Add<FBody3DComponent>();
    Lamp.Add<FCollider3DComponent>({.Radius = 10.0f});
    Lamp.Add<FJoint3DComponent>({.Type = EJoint3DType::Fixed});
    Test.Step(30);
    CHECK(FPhysics3DTest::GetLocation(Lamp).Z == doctest::Approx(450.0f).epsilon(0.002));

    // A parent with a body of its own: the joint holds on to it instead of the world, and both fall together
    Holder.Add<FBody3DComponent>();
    Holder.Add<FCollider3DComponent>({.Radius = 10.0f});
    Test.Step(30);
    CHECK(FPhysics3DTest::GetLocation(Holder).Z < 480.0f);
    CHECK((Lamp.Get<FTransformComponent>().Local.Location - FVector{0.0f, 0.0f, -50.0f}).Length() < 1.0f);

    // The holder made static again: a hinge about right lets the lamp swing, but not fall
    Holder.Edit<FBody3DComponent>().Type = EBody3DType::Static;
    Lamp.Edit<FJoint3DComponent>().Type = EJoint3DType::Hinge;
    Lamp.Edit<FJoint3DComponent>().Axis = FVector::Right();
    Lamp.Edit<FBody3DComponent>().Velocity = {100.0f, 0.0f, 0.0f};
    const FVector Pivot = FPhysics3DTest::GetLocation(Lamp);
    Test.Step(20);
    CHECK((FPhysics3DTest::GetLocation(Lamp) - Pivot).Length() < 1.0f);

    // Removed, the lamp falls
    Lamp.Remove<FJoint3DComponent>();
    Test.Step(30);
    CHECK(FPhysics3DTest::GetLocation(Lamp).Z < Pivot.Z - 50.0f);
}

TEST_CASE("Debug drawing shows a joint's line to its other body, and a hinge's axis with a ring")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    FPhysics3DDebug::AddCategories(Debug);
    Debug.SetShown(FPhysics3DDebug::Bodies, true);
    const MEntity Parent = World->CreateEntity("Parent");
    Parent.Add<FTransformComponent>();
    const MEntity Door = World->CreateEntity("Door");
    Door.Add<FTransformComponent>();
    CHECK(Door.SetParent(Parent));
    Door.Add<FBody3DComponent>();
    World->RefreshTransforms();
    TArray<FDebugShape> Shapes;
    FPhysics3DDebug::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.IsEmpty());

    Door.Add<FJoint3DComponent>({.Type = EJoint3DType::Fixed});
    FPhysics3DDebug::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.Num() == 1);

    Door.Edit<FJoint3DComponent>().Type = EJoint3DType::Hinge;
    Shapes.Clear();
    FPhysics3DDebug::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.Num() == 2 + 24);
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
    Far.Add<FBody3DEvents>();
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

    // A collider on a layer other than Default draws in that layer's hue
    const FColor Static = Debug.FindCategory(FPhysics3DDebug::Colliders)->Color;
    Debug.SetShown(FPhysics3DDebug::Triggers, false);
    Wall.Edit<FCollider3DComponent>().Layer = "Vehicle";
    World->FixedUpdate(1.0f / 60.0f);
    Shapes.Clear();
    FPhysics3DDebug::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    REQUIRE(Shapes.Num() == 12);
    CHECK(Shapes[0].Color != Static);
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

TEST_CASE("The collision of many meshes is made on workers before the first step, the same as without them")
{
    // Eight meshes, each on a static entity, which collides on its triangles, and a falling one, which collides on one hull
    const auto Run = [](MJobSystem* Jobs)
    {
        FPhysics3DTest Test({0.0f, 0.0f, -980.0f}, Jobs);
        Test.MakeGround(-1000.0f);
        TArray<float> Found;
        TArray<MEntity> Falling;
        for (int32 Index = 0; Index < 8; ++Index)
        {
            const FAssetId Mesh = FAssetId::New();
            const float Half = 20.0f + 5.0f * static_cast<float>(Index);
            Test.Loader->AddMeshData(Mesh, FPhysics3DTest::MakeBoxes({{-Half * 2.0f, 0.0f, 0.0f}, {Half * 2.0f, 0.0f, 0.0f}}, Half));
            const float X = static_cast<float>(Index) * 500.0f;
            const MEntity Still = Test.Make("Still", {X, 0.0f, 0.0f});
            Still.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Mesh});
            const MEntity Fall = Test.Make("Fall", {X, 2000.0f, 0.0f});
            Fall.Add<FBody3DComponent>();
            Fall.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Mesh});
            Falling.Add(Fall);
        }
        Test.Step();

        // The triangles leave the gap in the middle open; the hull fills it
        for (int32 Index = 0; Index < 8; ++Index)
        {
            const float X = static_cast<float>(Index) * 500.0f;
            Found.Add(Test.Physics.CastRay({X, 0.0f, 500.0f}, {X, 0.0f, -500.0f}).IsSet() ? 1.0f : 0.0f);
            Found.Add(Test.Physics.GetMass(Falling[Index]));
        }
        Test.Step(30);
        for (const MEntity Fall : Falling)
        {
            Found.Add(FPhysics3DTest::GetLocation(Fall).Z);
        }
        return Found;
    };
    const TArray<float> Alone = Run(nullptr);
    MJobSystem Jobs(3);
    const TArray<float> Shared = Run(&Jobs);
    REQUIRE(Alone.Num() == Shared.Num());
    CHECK(Alone[0] == 0.0f);
    CHECK(Alone[1] > 0.0f);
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

    const double Falling = Test.MeasureZone("Physics3D.Take", 20);
    const uint64 Landing = FTrace::Now();
    Test.Step(40);
    const double Landed = static_cast<double>(FTrace::Now() - Landing) / 1000000.0 / 40.0;
    const double Writing = Test.MeasureZone("Physics3D.Write", 60);
    Test.Step(180);
    const double Resting = Test.MeasureZone("Physics3D.Take", 60);
    CHECK(Test.Physics.GetTakenCount() == 0);
    MESSAGE("First step " << FirstStep << " ms; take while falling " << Falling << " ms, a step while the balls land " << Landed << " ms, write while settling " << Writing << " ms, take at rest " << Resting << " ms");
}
