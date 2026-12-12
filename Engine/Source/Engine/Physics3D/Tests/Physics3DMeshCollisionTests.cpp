#include "MPhysics3DTest.h"

TEST_CASE("A moving Mesh collider without collision pieces is one hull, which follows the entity's scale")
{
    const FAssetId Cube = FAssetId::New();
    TArray<FVector> Corners;
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        Corners.Add(FVector{50.0f, 50.0f, 50.0f}.GetBoxCorner(Corner));
    }
    Corners.Add({0.0f, 0.0f, 0.0f});
    const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    Test.Loader->AddMeshData(Cube, MPhysics3DTest::MakeMesh(Corners));
    Test.MakeGround();
    const MEntity Rock = Test.Make("Rock", {0.0f, 0.0f, 300.0f});
    Rock.EditComponent<FTransformComponent>().Local.Scale = {2.0f, 2.0f, 2.0f};
    Rock.AddComponent<FBody3DComponent>();
    Rock.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Cube});
    Test.Step(120);
    CHECK(MPhysics3DTest::GetLocation(Rock).Z == doctest::Approx(100.0f).epsilon(0.02));
    CHECK(Test.Physics.GetShapeCount(Rock) == 1);
    CHECK(Test.Physics.GetMass(Rock) == doctest::Approx(8000.0f).epsilon(0.01));

    // A mesh that cannot be read gives no shape, and the body stays
    const MEntity Missing = Test.Make("Missing", {1000.0f, 0.0f, 300.0f});
    Missing.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = FAssetId::New()});
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 3);
    CHECK(Test.Physics.GetShapeCount(Missing) == 0);
}

TEST_CASE(
    "A static Mesh collider without collision pieces collides on the mesh's triangles, and on one hull once it moves")
{
    // Two pillars in one mesh, with a gap between them that a hull would fill
    const FAssetId Pillars = FAssetId::New();
    const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    Test.Loader->AddMeshData(
        Pillars, MPhysics3DTest::MakeBoxes({{-200.0f, 0.0f, 50.0f}, {200.0f, 0.0f, 50.0f}}, 50.0f));
    Test.MakeGround();
    const MEntity Gate = Test.Make("Gate", {0.0f, 0.0f, 0.0f});
    Gate.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Pillars});
    const MEntity Through = Test.Make("Through", {0.0f, 0.0f, 300.0f});
    Through.AddComponent<FBody3DComponent>();
    Through.AddComponent<FCollider3DComponent>({.Radius = 20.0f});
    const MEntity OnTop = Test.Make("OnTop", {200.0f, 0.0f, 300.0f});
    OnTop.AddComponent<FBody3DComponent>();
    OnTop.AddComponent<FBody3DEvents>();
    OnTop.AddComponent<FCollider3DComponent>({.Radius = 20.0f});
    Test.Step(120);
    CHECK(MPhysics3DTest::GetLocation(Through).Z == doctest::Approx(20.0f).epsilon(0.05));
    CHECK(MPhysics3DTest::GetLocation(OnTop).Z == doctest::Approx(120.0f).epsilon(0.02));
    CHECK(Test.Physics.IsTouching(OnTop, Gate));

    // Made kinematic, the gate is one hull: a ball dropped in the gap rests on it
    Gate.AddComponent<FBody3DComponent>({.Type = EBody3DType::Kinematic});
    const MEntity Caught = Test.Make("Caught", {0.0f, 0.0f, 300.0f});
    Caught.AddComponent<FBody3DComponent>();
    Caught.AddComponent<FCollider3DComponent>({.Radius = 20.0f});
    Test.Step(120);
    CHECK(MPhysics3DTest::GetLocation(Caught).Z == doctest::Approx(120.0f).epsilon(0.02));
    CHECK(Test.Physics.GetShapeCount(Gate) == 1);
}

TEST_CASE("A Mesh collider takes the art's collision pieces, each placed by its node, and the body weighs their sum")
{
    // A box on the mesh itself, a box on a node 200 cm ahead, and a ball on a node 200 cm behind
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
    Test.MakeGround();
    const MEntity Body = Test.Make("Cart", {0.0f, 0.0f, 300.0f});
    Body.AddComponent<FBody3DComponent>();
    Body.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Cart});
    Test.Step();
    CHECK(Test.Physics.GetShapeCount(Body) == 3);
    const float Ball = 4.0f / 3.0f * FMath::Pi * 0.125f * 1000.0f;
    CHECK(Test.Physics.GetMass(Body) == doctest::Approx(2000.0f + Ball).epsilon(0.01));

    // Each piece is where its node is: rays meet the box ahead and the ball behind, at their tops
    const TOptional<FHit3D> Ahead = Test.Physics.CastRay({200.0f, 0.0f, 1000.0f}, {200.0f, 0.0f, 100.0f});
    const TOptional<FHit3D> Behind = Test.Physics.CastRay({-200.0f, 0.0f, 1000.0f}, {-200.0f, 0.0f, 100.0f});
    REQUIRE(Ahead.IsSet());
    REQUIRE(Behind.IsSet());
    CHECK(Ahead->Point.Z == doctest::Approx(MPhysics3DTest::GetLocation(Body).Z + 50.0f).epsilon(0.01));
    CHECK(Behind->Point.Z == doctest::Approx(MPhysics3DTest::GetLocation(Body).Z + 50.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.CastRay({100.0f, 0.0f, 1000.0f}, {100.0f, 0.0f, 100.0f}).IsSet());
}

TEST_CASE("An entity that draws a part collides on the part alone, in the part's own space: its pieces, else its "
          "triangles or hull")
{
    // A body box, and a lid part half a meter up whose box lies 300 cm along its own space, with a small piece 200 cm along it
    const auto MakeLid = [](bool bPieces)
    {
        FMeshData Mesh = MPhysics3DTest::MakeBoxes({{0.0f, 0.0f, 0.0f}, {300.0f, 0.0f, 0.0f}}, 50.0f);
        Mesh.Sections = {{.FirstIndex = 0, .IndexCount = 36}, {.FirstIndex = 36, .IndexCount = 36, .Part = 0}};
        Mesh.Nodes.Add(
            {.Name = "PART_Lid", .Transform = {.Location = {0.0f, 0.0f, 50.0f}, .Rotation = FQuat::Identity()}});
        Mesh.Nodes.Add({.Name = "COL_Box_Lid",
            .Parent = 0,
            .Transform = {.Location = {200.0f, 0.0f, 0.0f}, .Rotation = FQuat::Identity()}});
        Mesh.Parts.Add({.Node = 0});
        if (bPieces)
        {
            Mesh.Collision.Add({.Shape = EMeshCollisionShape::Box,
                .Node = 1,
                .Part = 0,
                .Points = MPhysics3DTest::MakeCorners(25.0f)});
        }
        return Mesh;
    };
    const FAssetId Chest = FAssetId::New();
    const FAssetId Crate = FAssetId::New();
    const MPhysics3DTest Test;
    Test.Loader->AddMeshData(Chest, MakeLid(true));
    Test.Loader->AddMeshData(Crate, MakeLid(false));
    const auto Place = [&Test](FStringView Name, FVector Location, FAssetId Mesh, FStringView Part)
    {
        const MEntity Entity = Test.Make(Name, Location);
        Entity.AddComponent<FStaticMeshComponent>({.Mesh = Mesh, .Part = FString(Part)});
        Entity.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh});
        return Entity;
    };
    const MEntity Lid = Place("Lid", {1000.0f, 0.0f, 0.0f}, Chest, "part_lid");
    const MEntity Body = Place("Body", {0.0f, 3000.0f, 0.0f}, Chest, "");
    const MEntity Plain = Place("Plain", {3000.0f, 0.0f, 0.0f}, Crate, "PART_Lid");
    const MEntity Moving = Place("Moving", {6000.0f, 0.0f, 0.0f}, Crate, "PART_Lid");
    Moving.AddComponent<FBody3DComponent>({.Type = EBody3DType::Kinematic});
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
    Body.EditComponent<FStaticMeshComponent>().Part = "PART_Lid";
    Test.Step();
    CHECK(Test.Physics.GetShapeCount(Body) == 1);
    const TOptional<FHit3D> Switched = Test.Physics.CastRay({200.0f, 3000.0f, 1000.0f}, {200.0f, 3000.0f, -1000.0f});
    REQUIRE(Switched.IsSet());
    CHECK(Switched->Point.Z == doctest::Approx(25.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.CastRay({0.0f, 3000.0f, 1000.0f}, {0.0f, 3000.0f, -1000.0f}).IsSet());
    Body.EditComponent<FStaticMeshComponent>().Part.Clear();
    Test.Step();
    CHECK(Test.Physics.CastRay({0.0f, 3000.0f, 1000.0f}, {0.0f, 3000.0f, -1000.0f}).IsSet());
    CHECK_FALSE(Test.Physics.CastRay({200.0f, 3000.0f, 1000.0f}, {200.0f, 3000.0f, -1000.0f}).IsSet());
}

TEST_CASE(
    "The debug drawing shows a mesh's collision: the art's pieces, or else the triangles or the one hull made, dimmer")
{
    FMeshData Pieces = MPhysics3DTest::MakeBoxes({{0.0f, 0.0f, 0.0f}}, 50.0f);
    Pieces.Nodes.Add(
        {.Name = "COL_Sphere_Behind", .Transform = {.Location = {-200.0f, 0.0f, 0.0f}, .Rotation = FQuat::Identity()}});
    Pieces.Collision.Add({.Shape = EMeshCollisionShape::Box, .Node = -1, .Points = MPhysics3DTest::MakeCorners(50.0f)});
    Pieces.Collision.Add(
        {.Shape = EMeshCollisionShape::Sphere, .Node = 0, .Points = MPhysics3DTest::MakeBall(50.0f, 0.0f)});
    const FAssetId Cube = FAssetId::New();
    const FAssetId Cart = FAssetId::New();
    const MPhysics3DTest Test;
    Test.Loader->AddMeshData(Cube, MPhysics3DTest::MakeBoxes({{0.0f, 0.0f, 0.0f}}, 50.0f));
    Test.Loader->AddMeshData(Cart, MoveTemp(Pieces));
    const MEntity Still = Test.Make("Still", {0.0f, 0.0f, 0.0f});
    Still.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Cube});
    const MEntity Moving = Test.Make("Moving", {0.0f, 1000.0f, 0.0f});
    Moving.AddComponent<FBody3DComponent>({.Type = EBody3DType::Kinematic});
    Moving.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Cube});
    const MEntity Authored = Test.Make("Authored", {0.0f, 2000.0f, 0.0f});
    Authored.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Cart});
    Test.Step();
    const FColor Color = FColor::White();
    const auto Draw = [&Test, Color](MEntity Entity)
    {
        TArray<FDebugShape> Shapes;
        FPhysics3DDebug::AddMeshCollision(Test.Physics, Entity, Entity.GetComponent<FTransformComponent>().World, Color, Shapes);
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
    Capsule.Collision.Add({.Shape = EMeshCollisionShape::Capsule, .Points = MPhysics3DTest::MakeBall(25.0f, 50.0f)});
    FMeshData Cube;
    Cube.Collision.Add({.Shape = EMeshCollisionShape::Sphere, .Points = MPhysics3DTest::MakeCorners(50.0f)});
    const FAssetId CapsuleId = FAssetId::New();
    const FAssetId CubeId = FAssetId::New();
    const MPhysics3DTest Test;
    Test.Loader->AddMeshData(CapsuleId, MoveTemp(Capsule));
    Test.Loader->AddMeshData(CubeId, MoveTemp(Cube));
    const MEntity Pill = Test.Make("Pill", {0.0f, 0.0f, 0.0f});
    Pill.AddComponent<FBody3DComponent>();
    Pill.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = CapsuleId});
    const MEntity Block = Test.Make("Block", {1000.0f, 0.0f, 0.0f});
    Block.AddComponent<FBody3DComponent>();
    Block.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = CubeId});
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
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Box, .Points = MPhysics3DTest::MakeCorners(50.0f)});
    Mesh.Collision.Add({.Shape = EMeshCollisionShape::Sphere, .Points = MPhysics3DTest::MakeBall(50.0f, 0.0f)});
    const FAssetId Pieces = FAssetId::New();
    const MPhysics3DTest Test;
    Test.Loader->AddMeshData(Pieces, MoveTemp(Mesh));
    const MEntity Even = Test.Make("Even", {0.0f, 0.0f, 0.0f});
    Even.EditComponent<FTransformComponent>().Local.Scale = {2.0f, 2.0f, 2.0f};
    Even.AddComponent<FBody3DComponent>();
    Even.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Pieces});
    const MEntity Long = Test.Make("Long", {1000.0f, 0.0f, 0.0f});
    Long.EditComponent<FTransformComponent>().Local.Scale = {2.0f, 1.0f, 1.0f};
    Long.AddComponent<FBody3DComponent>();
    Long.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Pieces});
    Test.Step();
    const float Ball = 4.0f / 3.0f * FMath::Pi * 0.125f * 1000.0f;
    CHECK(Test.Physics.GetMass(Even) == doctest::Approx(8.0f * (1000.0f + Ball)).epsilon(0.01));
    CHECK(Test.Physics.GetMass(Long) == doctest::Approx(2000.0f + Ball).epsilon(0.01));

    // A new scale makes the shapes again
    Long.EditComponent<FTransformComponent>().Local.Scale = {1.0f, 1.0f, 1.0f};
    Test.Step();
    CHECK(Test.Physics.GetMass(Long) == doctest::Approx(1000.0f + Ball).epsilon(0.01));
}

TEST_CASE(
    "Boxes, balls, capsules and height fields follow the entity's scale, and a new scale makes them again in place")
{
    const FAssetId Flat = FAssetId::New();
    const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    Test.Loader->AddHeightMap(Flat, FGrayImage{.Width = 2, .Height = 2, .Pixels = {65535, 65535, 65535, 65535}});

    // A 1 m box stretched 3 times along X, a ball and a capsule twice as big, each moved by its scaled offset
    const MEntity Box = Test.Make("Box", {0.0f, 0.0f, 0.0f});
    Box.EditComponent<FTransformComponent>().Local.Scale = {3.0f, 1.0f, 1.0f};
    Box.AddComponent<FBody3DComponent>();
    Box.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {100.0f, 100.0f, 100.0f}});
    const MEntity Ball = Test.Make("Ball", {0.0f, 1000.0f, 0.0f});
    Ball.EditComponent<FTransformComponent>().Local.Scale = {2.0f, 2.0f, 2.0f};
    Ball.AddComponent<FBody3DComponent>({.GravityScale = 0.0f});
    Ball.AddComponent<FCollider3DComponent>(
        {.Shape = ECollider3DShape::Sphere, .Radius = 50.0f, .Offset = {0.0f, 0.0f, 100.0f}});
    const MEntity Capsule = Test.Make("Capsule", {0.0f, 2000.0f, 0.0f});
    Capsule.EditComponent<FTransformComponent>().Local.Scale = {2.0f, 2.0f, 2.0f};
    Capsule.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Capsule, .Radius = 25.0f, .Height = 200.0f});

    // A field of 10 by 10 m and 1 m high, scaled to 20 by 20 m and 3 m high
    const MEntity Field = Test.Make("Field", {0.0f, 5000.0f, 0.0f});
    Field.EditComponent<FTransformComponent>().Local.Scale = {2.0f, 2.0f, 3.0f};
    Field.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::HeightField,
        .Size = {1000.0f, 1000.0f, 0.0f},
        .HeightMap = Flat,
        .HeightRange = {0.0f, 100.0f}});
    Test.Step();
    const float Cube = 1000.0f;
    CHECK(Test.Physics.GetMass(Box) == doctest::Approx(3.0f * Cube).epsilon(0.01));
    CHECK(
        Test.Physics.GetMass(Ball) == doctest::Approx(8.0f * 4.0f / 3.0f * FMath::Pi * 0.125f * 1000.0f).epsilon(0.01));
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
    Box.EditComponent<FTransformComponent>().Local.Scale = {1.0f, 1.0f, 1.0f};
    Field.EditComponent<FTransformComponent>().Local.Scale = {1.0f, 1.0f, 1.0f};
    Test.Step();
    CHECK(Test.Physics.GetMass(Box) == doctest::Approx(Cube).epsilon(0.01));
    CHECK(HitZ(400.0f, 5000.0f) == doctest::Approx(100.0f).epsilon(0.01));
    CHECK(HitZ(600.0f, 5000.0f) == doctest::Approx(-1.0f));

    // The debug drawing follows the scale: the capsule is drawn 50 cm around its axis, not 25
    MDebugDraw& Debug = Test.World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    MDebugCategories Categories;
    Categories.RegisterPhysics();
    Debug.AddCategories(Categories);
    Debug.SetShown(MDebugCategories::Colliders, true);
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
    const MPhysics3DTest Test;
    const TArray<FVector> SmallCorners = MPhysics3DTest::MakeCorners(50.0f);
    const TArray<FVector> LargeCorners = MPhysics3DTest::MakeCorners(100.0f);
    Test.Loader->AddMeshData(Small, MPhysics3DTest::MakeMesh(SmallCorners));
    Test.Loader->AddMeshData(Large, MPhysics3DTest::MakeMesh(LargeCorners));
    const MEntity Crate = Test.Make("Crate", {0.0f, 0.0f, 0.0f});
    Crate.AddComponent<FStaticMeshComponent>().Mesh = Small;
    Crate.AddComponent<FBody3DComponent>();
    Crate.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh});
    Test.Step();
    CHECK(Test.Physics.GetMass(Crate) == doctest::Approx(1000.0f).epsilon(0.01));
    Crate.EditComponent<FStaticMeshComponent>().Mesh = Large;
    Test.Step();
    CHECK(Test.Physics.GetMass(Crate) == doctest::Approx(8000.0f).epsilon(0.01));
}

TEST_CASE("A mesh's collision is made again when the loader has a new copy of the mesh, for every body that uses it")
{
    const FAssetId Rock = FAssetId::New();
    const MPhysics3DTest Test;
    Test.Loader->AddMeshData(Rock, MPhysics3DTest::MakeBoxes({{0.0f, 0.0f, 0.0f}}, 50.0f));
    const MEntity Before = Test.Make("Before", {0.0f, 0.0f, 0.0f});
    Before.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Rock});
    Test.Step();
    const TOptional<FHit3D> Small = Test.Physics.CastRay({0.0f, 0.0f, 1000.0f}, {0.0f, 0.0f, -1000.0f});
    REQUIRE(Small.IsSet());
    CHECK(Small->Point.Z == doctest::Approx(50.0f).epsilon(0.001));

    // The mesh grows to twice the size: the collider made before and one made now both take it
    Test.Loader->AddMeshData(Rock, MPhysics3DTest::MakeBoxes({{0.0f, 0.0f, 0.0f}}, 100.0f));
    const MEntity After = Test.Make("After", {1000.0f, 0.0f, 0.0f});
    After.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Rock});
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
    const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const TArray<FVector> Points = MPhysics3DTest::MakeBall(50.0f, 0.0f, 20, 30);
    Test.Loader->AddMeshData(Ball, MPhysics3DTest::MakeMesh(Points));
    Test.MakeGround();
    const MEntity Rock = Test.Make("Rock", {0.0f, 0.0f, 200.0f});
    Rock.AddComponent<FBody3DComponent>();
    Rock.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Ball});
    Test.Step(180);

    // Its corners are points of the ball, so it rests a little lower than the ball would
    CHECK(Test.Physics.GetShapeCount(Rock) == 1);
    CHECK(MPhysics3DTest::GetLocation(Rock).Z > 40.0f);
    CHECK(MPhysics3DTest::GetLocation(Rock).Z < 51.0f);
}

TEST_CASE("A hull of a rounded mesh of thousands of points keeps a shape")
{
    // A ball of 2,000 points, such as a boulder exported from a modeling tool, on a kinematic body, which takes a hull
    const FAssetId Boulder = FAssetId::New();
    const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const TArray<FVector> Points = MPhysics3DTest::MakeBall(100.0f, 0.0f, 40, 50);
    Test.Loader->AddMeshData(Boulder, MPhysics3DTest::MakeMesh(Points));
    Test.MakeGround();
    const MEntity Rock = Test.Make("Rock", {0.0f, 0.0f, 0.0f});
    Rock.AddComponent<FBody3DComponent>({.Type = EBody3DType::Kinematic});
    Rock.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh, .Mesh = Boulder});

    // A ball dropped on top rests on the hull, near its top
    const MEntity Ball = Test.Make("Ball", {0.0f, 0.0f, 400.0f});
    Ball.AddComponent<FBody3DComponent>();
    Ball.AddComponent<FBody3DEvents>();
    Ball.AddComponent<FCollider3DComponent>({.Radius = 20.0f});
    Test.Step(240);
    CHECK(MPhysics3DTest::GetLocation(Ball).Z > 100.0f);
    CHECK(Test.Physics.IsTouching(Ball, Rock));
    CHECK(Test.Physics.GetShapeCount(Rock) == 1);
}

TEST_CASE("A height field's scaled numbers say where the physics puts its top, stretched or flipped along Z")
{
    const FAssetId Flat = FAssetId::New();
    const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    Test.Loader->AddHeightMap(Flat, FGrayImage{.Width = 2, .Height = 2, .Pixels = {65535, 65535, 65535, 65535}});

    // A 10 by 10 m field 1 m high, raised 50 cm, placed twice: scaled 2 times along Z, and flipped along Z
    const FCollider3DComponent Placed{.Shape = ECollider3DShape::HeightField,
        .Size = {1000.0f, 1000.0f, 0.0f},
        .Offset = {0.0f, 0.0f, 50.0f},
        .HeightMap = Flat,
        .HeightRange = {0.0f, 100.0f}};
    const TStaticArray<float, 2> Scales{2.0f, -1.0f};
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const MEntity Field = Test.Make("Field", {0.0f, 5000.0f * static_cast<float>(Index), 0.0f});
        Field.EditComponent<FTransformComponent>().Local.Scale = {1.0f, 1.0f, Scales[Index]};
        Field.AddComponent<FCollider3DComponent>(Placed);
    }
    Test.Step();
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const FCollider3DComponent Scaled = MPhysics3D::GetScaledCollider(Placed, {1.0f, 1.0f, Scales[Index]});
        const float Y = 5000.0f * static_cast<float>(Index) + 100.0f;
        const TOptional<FHit3D> Hit = Test.Physics.CastRay({-100.0f, Y, 2000.0f}, {-100.0f, Y, -2000.0f});
        REQUIRE(Hit.IsSet());
        CHECK(Hit->Point.Z == doctest::Approx(Scaled.Offset.Z + Scaled.HeightRange.Y).epsilon(0.01));
    }
}
