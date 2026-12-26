#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Types/FBody3DEvents.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MPhysics3DTest.h"

TEST_CASE("A moving Mesh collider without collision pieces is one hull, which follows the entity's scale")
{
    const FAssetId Cube = FAssetId::New();
    TArray<FVector> Corners;
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        Corners.Add(FVector(50.0f, 50.0f, 50.0f).GetBoxCorner(Corner));
    }
    Corners.Add(FVector(0.0f, 0.0f, 0.0f));
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    Test.Loader->AddMeshData(Cube, MPhysics3DTest::MakeMesh(Corners));
    Test.MakeGround();
    const FEntity Rock = Test.Make("Rock", FVector(0.0f, 0.0f, 300.0f));
    Rock.EditComponent<CTransformComponent>().Local.Scale = FVector(2.0f, 2.0f, 2.0f);
    Rock.AddComponent<CBody3DComponent>();
    Rock.AddComponent(MPhysics3DTest::MakeMeshCollider(Cube));
    Test.Step(120);
    CHECK(MPhysics3DTest::GetLocation(Rock).Z == doctest::Approx(100.0f).epsilon(0.02));
    CHECK(Test.Physics.GetShapeCount(Rock) == 1);
    CHECK(Test.Physics.GetMass(Rock) == doctest::Approx(8000.0f).epsilon(0.01));

    // A mesh that cannot be read gives no shape, and the body stays
    const FEntity Missing = Test.Make("Missing", FVector(1000.0f, 0.0f, 300.0f));
    Missing.AddComponent(MPhysics3DTest::MakeMeshCollider(FAssetId::New()));
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 3);
    CHECK(Test.Physics.GetShapeCount(Missing) == 0);
}

TEST_CASE(
    "A static Mesh collider without collision pieces collides on the mesh's triangles, and on one hull once it moves")
{
    // Two pillars in one mesh, with a gap between them that a hull would fill
    const FAssetId Pillars = FAssetId::New();
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    Test.Loader->AddMeshData(
        Pillars, MPhysics3DTest::MakeBoxes({FVector(-200.0f, 0.0f, 50.0f), FVector(200.0f, 0.0f, 50.0f)}, 50.0f));
    Test.MakeGround();
    const FEntity Gate = Test.Make("Gate", FVector(0.0f, 0.0f, 0.0f));
    Gate.AddComponent(MPhysics3DTest::MakeMeshCollider(Pillars));
    const FEntity Through = Test.Make("Through", FVector(0.0f, 0.0f, 300.0f));
    Through.AddComponent<CBody3DComponent>();
    Through.AddComponent<CCollider3DComponent>().Radius = 20.0f;
    const FEntity OnTop = Test.Make("OnTop", FVector(200.0f, 0.0f, 300.0f));
    OnTop.AddComponent<CBody3DComponent>();
    OnTop.AddComponent<FBody3DEvents>();
    OnTop.AddComponent<CCollider3DComponent>().Radius = 20.0f;
    Test.Step(120);
    CHECK(MPhysics3DTest::GetLocation(Through).Z == doctest::Approx(20.0f).epsilon(0.05));
    CHECK(MPhysics3DTest::GetLocation(OnTop).Z == doctest::Approx(120.0f).epsilon(0.02));
    CHECK(Test.Physics.IsTouching(OnTop, Gate));

    // Made kinematic, the gate is one hull: a ball dropped in the gap rests on it
    Gate.AddComponent<CBody3DComponent>().Type = EBody3DType::Kinematic;
    const FEntity Caught = Test.Make("Caught", FVector(0.0f, 0.0f, 300.0f));
    Caught.AddComponent<CBody3DComponent>();
    Caught.AddComponent<CCollider3DComponent>().Radius = 20.0f;
    Test.Step(120);
    CHECK(MPhysics3DTest::GetLocation(Caught).Z == doctest::Approx(120.0f).epsilon(0.02));
    CHECK(Test.Physics.GetShapeCount(Gate) == 1);
}

TEST_CASE("A static mesh is solid from the sides that it shows, mirrored too")
{
    // A box around the origin, with its corners in the order of every mesh that is imported or built
    const FAssetId Block = FAssetId::New();
    MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    FMeshData Mesh = LMeshesLibrary::MakeBox(200.0f);
    for (FMeshVertex& Vertex : Mesh.Vertices)
    {
        Vertex.Position.Z -= 100.0f;
    }
    Test.Loader->AddMeshData(Block, MoveTemp(Mesh));
    for (const float Side : {1.0f, -1.0f})
    {
        const FEntity Still = Test.Make("Still", FVector(0.0f, Side * 500.0f, 0.0f));
        Still.EditComponent<CTransformComponent>().Local.Scale.X = Side;
        Still.AddComponent(MPhysics3DTest::MakeMeshCollider(Block));
        const FEntity Ball = Test.Make("Ball", FVector(0.0f, Side * 500.0f + 50.0f, 200.0f));
        Ball.AddComponent<CBody3DComponent>();
        Ball.AddComponent<CCollider3DComponent>().Radius = 20.0f;
        FCharacterMove3D Move;
        Move.Location = FVector(-50.0f, Side * 500.0f, 250.0f);
        for (int32 Index = 0; Index < 60; ++Index)
        {
            Test.Step();
            Move.Velocity = FVector(0.0f, 0.0f, -300.0f);
            Move.Location = Test.Physics.MoveCharacter(Move, 1.0f / 60.0f).Location;
        }
        CHECK(MPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(120.0f).epsilon(0.02));
        CHECK(Move.Location.Z == doctest::Approx(190.0f).epsilon(0.02));

        // A line meets each side from outside, and leaves from inside
        const FVector Middle(0.0f, Side * 500.0f, 0.0f);
        for (const FVector& Way : {FVector::Up(), -FVector::Up(), FVector::Right(), -FVector::Right(), FVector::Forward(), -FVector::Forward()})
        {
            // Beside the ball that lies on top
            const FVector From = Middle + FVector(30.0f, -50.0f, 30.0f);
            const TOptional<FHit3D> In = Test.Physics.CastRay(From + Way * 400.0f, From - Way * 400.0f);
            REQUIRE(In.IsSet());
            CHECK(FVector::DotProduct(In->Point - Middle, Way) == doctest::Approx(100.0f));
            CHECK(FVector::DotProduct(In->Normal, Way) == doctest::Approx(1.0f));
            CHECK_FALSE(Test.Physics.CastRay(From, From + Way * 400.0f).IsSet());
        }
    }
}

TEST_CASE("The collision that a prefab's entities need is there before the first copy of it is made")
{
    // The rock of a prefab is in a world of its own, which takes no steps
    const FAssetId Mesh = FAssetId::New();
    const MPhysics3DTest Test;
    Test.Loader->Acquire(Mesh);
    Test.Loader->AddMeshData(Mesh, MPhysics3DTest::MakeBoxes({FVector(0.0f, 0.0f, 0.0f)}, 50.0f));
    const TUniquePtr<MWorld> Prefab = MWorld::Create();
    const FEntity Pattern = Prefab->CreateEntity("Rock");
    Pattern.SetId(FEntityId::New());
    Pattern.AddComponent<CTransformComponent>();
    Pattern.AddComponent(MPhysics3DTest::MakeMeshCollider(Mesh));
    const TArray<FEntity> Entities = Prefab->GetAuthoredEntities();
    REQUIRE(Entities.Num() == 1);
    Test.Physics.Prepare(Entities);
    CHECK(Test.Physics.GetBodyCount() == 0);

    // With the mesh gone, only what was prepared can give a body its shape
    Test.Loader->Release(Mesh);
    REQUIRE_FALSE(Test.Loader->FindMeshData(Mesh).IsValid());
    const FEntity Rock = Test.Make("Rock", FVector(0.0f, 0.0f, 0.0f));
    Rock.AddComponent(MPhysics3DTest::MakeMeshCollider(Mesh));
    Test.Step();
    CHECK(Test.Physics.GetShapeCount(Rock) == 1);
    CHECK(Test.Physics.CastRay(FVector(0.0f, 0.0f, 500.0f), FVector(0.0f, 0.0f, -500.0f)).IsSet());
}

TEST_CASE("A Mesh collider takes the art's collision pieces, each placed by its node, and the body weighs their sum")
{
    // A box on the mesh itself, a box on a node 200 cm ahead, and a ball on a node 200 cm behind
    FMeshData Mesh = MPhysics3DTest::MakeBoxes({FVector(0.0f, 0.0f, 0.0f)}, 50.0f);
    MPhysics3DTest::AddNode(Mesh, "COL_Box_Ahead", FVector(200.0f, 0.0f, 0.0f));
    MPhysics3DTest::AddNode(Mesh, "COL_Sphere_Behind", FVector(-200.0f, 0.0f, 0.0f));
    MPhysics3DTest::AddPiece(Mesh, EMeshCollisionShape::Box, MPhysics3DTest::MakeCorners(50.0f));
    MPhysics3DTest::AddPiece(Mesh, EMeshCollisionShape::Box, MPhysics3DTest::MakeCorners(50.0f), 0);
    MPhysics3DTest::AddPiece(Mesh, EMeshCollisionShape::Sphere, MPhysics3DTest::MakeBall(50.0f, 0.0f), 1);
    const FAssetId Cart = FAssetId::New();
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    Test.Loader->AddMeshData(Cart, MoveTemp(Mesh));
    Test.MakeGround();
    const FEntity Body = Test.Make("Cart", FVector(0.0f, 0.0f, 300.0f));
    Body.AddComponent<CBody3DComponent>();
    Body.AddComponent(MPhysics3DTest::MakeMeshCollider(Cart));
    Test.Step();
    CHECK(Test.Physics.GetShapeCount(Body) == 3);
    const float Ball = 4.0f / 3.0f * LMathLibrary::Pi * 0.125f * 1000.0f;
    CHECK(Test.Physics.GetMass(Body) == doctest::Approx(2000.0f + Ball).epsilon(0.01));

    // Each piece is where its node is: rays meet the box ahead and the ball behind, at their tops
    const TOptional<FHit3D> Ahead = Test.Physics.CastRay(FVector(200.0f, 0.0f, 1000.0f), FVector(200.0f, 0.0f, 100.0f));
    const TOptional<FHit3D> Behind = Test.Physics.CastRay(FVector(-200.0f, 0.0f, 1000.0f), FVector(-200.0f, 0.0f, 100.0f));
    REQUIRE(Ahead.IsSet());
    REQUIRE(Behind.IsSet());
    CHECK(Ahead->Point.Z == doctest::Approx(MPhysics3DTest::GetLocation(Body).Z + 50.0f).epsilon(0.01));
    CHECK(Behind->Point.Z == doctest::Approx(MPhysics3DTest::GetLocation(Body).Z + 50.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.CastRay(FVector(100.0f, 0.0f, 1000.0f), FVector(100.0f, 0.0f, 100.0f)).IsSet());
}

TEST_CASE("An entity that draws a part collides on the part alone, in the part's own space: its pieces, else its "
          "triangles or hull")
{
    // A body box and a lid part half a meter up, holding a box and a small piece
    const auto MakeLid = [](bool bPieces)
    {
        FMeshData Mesh = MPhysics3DTest::MakeBoxes({FVector(0.0f, 0.0f, 0.0f), FVector(300.0f, 0.0f, 0.0f)}, 50.0f);
        Mesh.Sections[0].IndexCount = 36;
        FMeshSection LidSection = Mesh.Sections[0];
        LidSection.FirstIndex = 36;
        LidSection.Part = 0;
        Mesh.Sections.Add(LidSection);
        MPhysics3DTest::AddNode(Mesh, "PART_Lid", FVector(0.0f, 0.0f, 50.0f));
        MPhysics3DTest::AddNode(Mesh, "COL_Box_Lid", FVector(200.0f, 0.0f, 0.0f), 0);
        FMeshPart LidPart;
        LidPart.Node = 0;
        Mesh.Parts.Add(LidPart);
        if (bPieces)
        {
            MPhysics3DTest::AddPiece(Mesh, EMeshCollisionShape::Box, MPhysics3DTest::MakeCorners(25.0f), 1);
            Mesh.Collision[0].Part = 0;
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
        const FEntity Entity = Test.Make(Name, Location);
        CStaticMeshComponent Drawn;
        Drawn.Mesh = Mesh;
        Drawn.Part = FString(Part);
        Entity.AddComponent(Drawn);
        Entity.AddComponent<CCollider3DComponent>().Shape = ECollider3DShape::Mesh;
        return Entity;
    };
    const FEntity Lid = Place("Lid", FVector(1000.0f, 0.0f, 0.0f), Chest, "part_lid");
    const FEntity Body = Place("Body", FVector(0.0f, 3000.0f, 0.0f), Chest, "");
    const FEntity Plain = Place("Plain", FVector(3000.0f, 0.0f, 0.0f), Crate, "PART_Lid");
    const FEntity Moving = Place("Moving", FVector(6000.0f, 0.0f, 0.0f), Crate, "PART_Lid");
    Moving.AddComponent<CBody3DComponent>().Type = EBody3DType::Kinematic;
    const FEntity Missing = Place("Missing", FVector(9000.0f, 0.0f, 0.0f), Chest, "PART_Hinge");
    Test.Step();

    // The lid's box moves with the entity, where the part's node put it
    CHECK(Test.Physics.GetShapeCount(Lid) == 1);
    const TOptional<FHit3D> Piece = Test.Physics.CastRay(FVector(1200.0f, 0.0f, 1000.0f), FVector(1200.0f, 0.0f, -1000.0f));
    REQUIRE(Piece.IsSet());
    CHECK(Piece->Point.Z == doctest::Approx(25.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.CastRay(FVector(1000.0f, 0.0f, 1000.0f), FVector(1000.0f, 0.0f, -1000.0f)).IsSet());
    CHECK_FALSE(Test.Physics.CastRay(FVector(1300.0f, 0.0f, 1000.0f), FVector(1300.0f, 0.0f, -1000.0f)).IsSet());

    // The body has no pieces of its own, so it collides on its triangles, the lid's left out
    CHECK(Test.Physics.GetShapeCount(Body) == 1);
    const TOptional<FHit3D> Triangles = Test.Physics.CastRay(FVector(0.0f, 3000.0f, 1000.0f), FVector(0.0f, 3000.0f, -1000.0f));
    REQUIRE(Triangles.IsSet());
    CHECK(Triangles->Point.Z == doctest::Approx(50.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.CastRay(FVector(300.0f, 3000.0f, 1000.0f), FVector(300.0f, 3000.0f, -1000.0f)).IsSet());

    // Without pieces, a part collides on its triangles, or as a hull when it moves
    const TOptional<FHit3D> PlainHit = Test.Physics.CastRay(FVector(3300.0f, 0.0f, 1000.0f), FVector(3300.0f, 0.0f, -1000.0f));
    const TOptional<FHit3D> MovingHit = Test.Physics.CastRay(FVector(6300.0f, 0.0f, 1000.0f), FVector(6300.0f, 0.0f, -1000.0f));
    CHECK(Test.Physics.GetShapeCount(Plain) == 1);
    CHECK(Test.Physics.GetShapeCount(Moving) == 1);
    REQUIRE(PlainHit.IsSet());
    REQUIRE(MovingHit.IsSet());
    CHECK(PlainHit->Point.Z == doctest::Approx(50.0f).epsilon(0.01));
    CHECK(MovingHit->Point.Z == doctest::Approx(50.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.CastRay(FVector(3000.0f, 0.0f, 1000.0f), FVector(3000.0f, 0.0f, -1000.0f)).IsSet());
    CHECK_FALSE(Test.Physics.CastRay(FVector(6000.0f, 0.0f, 1000.0f), FVector(6000.0f, 0.0f, -1000.0f)).IsSet());

    // A part the mesh does not have gives no shapes
    CHECK(Test.Physics.GetShapeCount(Missing) == 0);

    // Naming another part, or none, makes the shapes again from what is named now
    Body.EditComponent<CStaticMeshComponent>().Part = "PART_Lid";
    Test.Step();
    CHECK(Test.Physics.GetShapeCount(Body) == 1);
    const TOptional<FHit3D> Switched = Test.Physics.CastRay(FVector(200.0f, 3000.0f, 1000.0f), FVector(200.0f, 3000.0f, -1000.0f));
    REQUIRE(Switched.IsSet());
    CHECK(Switched->Point.Z == doctest::Approx(25.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.CastRay(FVector(0.0f, 3000.0f, 1000.0f), FVector(0.0f, 3000.0f, -1000.0f)).IsSet());
    Body.EditComponent<CStaticMeshComponent>().Part.Clear();
    Test.Step();
    CHECK(Test.Physics.CastRay(FVector(0.0f, 3000.0f, 1000.0f), FVector(0.0f, 3000.0f, -1000.0f)).IsSet());
    CHECK_FALSE(Test.Physics.CastRay(FVector(200.0f, 3000.0f, 1000.0f), FVector(200.0f, 3000.0f, -1000.0f)).IsSet());
}

TEST_CASE(
    "The debug drawing shows a mesh's collision: the art's pieces, or else the triangles or the one hull made, dimmer")
{
    FMeshData Pieces = MPhysics3DTest::MakeBoxes({FVector(0.0f, 0.0f, 0.0f)}, 50.0f);
    MPhysics3DTest::AddNode(Pieces, "COL_Sphere_Behind", FVector(-200.0f, 0.0f, 0.0f));
    MPhysics3DTest::AddPiece(Pieces, EMeshCollisionShape::Box, MPhysics3DTest::MakeCorners(50.0f));
    MPhysics3DTest::AddPiece(Pieces, EMeshCollisionShape::Sphere, MPhysics3DTest::MakeBall(50.0f, 0.0f), 0);
    const FAssetId Cube = FAssetId::New();
    const FAssetId Cart = FAssetId::New();
    const MPhysics3DTest Test;
    Test.Loader->AddMeshData(Cube, MPhysics3DTest::MakeBoxes({FVector(0.0f, 0.0f, 0.0f)}, 50.0f));
    Test.Loader->AddMeshData(Cart, MoveTemp(Pieces));
    const FEntity Still = Test.Make("Still", FVector(0.0f, 0.0f, 0.0f));
    Still.AddComponent(MPhysics3DTest::MakeMeshCollider(Cube));
    const FEntity Moving = Test.Make("Moving", FVector(0.0f, 1000.0f, 0.0f));
    Moving.AddComponent<CBody3DComponent>().Type = EBody3DType::Kinematic;
    Moving.AddComponent(MPhysics3DTest::MakeMeshCollider(Cube));
    const FEntity Authored = Test.Make("Authored", FVector(0.0f, 2000.0f, 0.0f));
    Authored.AddComponent(MPhysics3DTest::MakeMeshCollider(Cart));
    Test.Step();
    const FColor Color = FColor::White();
    const auto Draw = [&Test, Color](FEntity Entity)
    {
        TArray<FDebugShape> Shapes;
        LPhysics3DDebugLibrary::AddMeshCollision(Test.Physics, Entity, Entity.GetComponent<CTransformComponent>().World, Color, Shapes);
        return Shapes;
    };

    // A static body shows twelve triangles, a moving body a twelve-edge hull, both dimmer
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
        CHECK(LMathLibrary::Abs(Shape.From.Y - 1000.0f) <= 50.01f);
    }
}

TEST_CASE("Round collision pieces are fitted as balls and capsules; a piece that is not round is its hull")
{
    // A capsule of radius 25 along X, 100 cm between its ends' centers
    FMeshData Capsule;
    MPhysics3DTest::AddPiece(Capsule, EMeshCollisionShape::Capsule, MPhysics3DTest::MakeBall(25.0f, 50.0f));
    FMeshData Cube;
    MPhysics3DTest::AddPiece(Cube, EMeshCollisionShape::Sphere, MPhysics3DTest::MakeCorners(50.0f));
    const FAssetId CapsuleId = FAssetId::New();
    const FAssetId CubeId = FAssetId::New();
    const MPhysics3DTest Test;
    Test.Loader->AddMeshData(CapsuleId, MoveTemp(Capsule));
    Test.Loader->AddMeshData(CubeId, MoveTemp(Cube));
    const FEntity Pill = Test.Make("Pill", FVector(0.0f, 0.0f, 0.0f));
    Pill.AddComponent<CBody3DComponent>();
    Pill.AddComponent(MPhysics3DTest::MakeMeshCollider(CapsuleId));
    const FEntity Block = Test.Make("Block", FVector(1000.0f, 0.0f, 0.0f));
    Block.AddComponent<CBody3DComponent>();
    Block.AddComponent(MPhysics3DTest::MakeMeshCollider(CubeId));
    Test.Step();
    const float CapsuleVolume = LMathLibrary::Pi * 0.0625f * 1.0f + 4.0f / 3.0f * LMathLibrary::Pi * 0.015625f;
    CHECK(Test.Physics.GetMass(Pill) == doctest::Approx(CapsuleVolume * 1000.0f).epsilon(0.01));
    CHECK(Test.Physics.GetMass(Block) == doctest::Approx(1000.0f).epsilon(0.01));

    // A ray along the capsule's side meets it at its radius, and one past its end misses
    const TOptional<FHit3D> Side = Test.Physics.CastRay(FVector(40.0f, 0.0f, 500.0f), FVector(40.0f, 0.0f, -500.0f));
    REQUIRE(Side.IsSet());
    CHECK(Side->Point.Z == doctest::Approx(25.0f).epsilon(0.01));
    CHECK_FALSE(Test.Physics.CastRay(FVector(80.0f, 0.0f, 500.0f), FVector(80.0f, 0.0f, -500.0f)).IsSet());
}

TEST_CASE("A mesh's collision follows the entity's scale: hulls on every axis, balls at the smallest")
{
    FMeshData Mesh;
    MPhysics3DTest::AddPiece(Mesh, EMeshCollisionShape::Box, MPhysics3DTest::MakeCorners(50.0f));
    MPhysics3DTest::AddPiece(Mesh, EMeshCollisionShape::Sphere, MPhysics3DTest::MakeBall(50.0f, 0.0f));
    const FAssetId Pieces = FAssetId::New();
    const MPhysics3DTest Test;
    Test.Loader->AddMeshData(Pieces, MoveTemp(Mesh));
    const FEntity Even = Test.Make("Even", FVector(0.0f, 0.0f, 0.0f));
    Even.EditComponent<CTransformComponent>().Local.Scale = FVector(2.0f, 2.0f, 2.0f);
    Even.AddComponent<CBody3DComponent>();
    Even.AddComponent(MPhysics3DTest::MakeMeshCollider(Pieces));
    const FEntity Long = Test.Make("Long", FVector(1000.0f, 0.0f, 0.0f));
    Long.EditComponent<CTransformComponent>().Local.Scale = FVector(2.0f, 1.0f, 1.0f);
    Long.AddComponent<CBody3DComponent>();
    Long.AddComponent(MPhysics3DTest::MakeMeshCollider(Pieces));
    Test.Step();
    const float Ball = 4.0f / 3.0f * LMathLibrary::Pi * 0.125f * 1000.0f;
    CHECK(Test.Physics.GetMass(Even) == doctest::Approx(8.0f * (1000.0f + Ball)).epsilon(0.01));
    CHECK(Test.Physics.GetMass(Long) == doctest::Approx(2000.0f + Ball).epsilon(0.01));

    // A new scale makes the shapes again
    Long.EditComponent<CTransformComponent>().Local.Scale = FVector(1.0f, 1.0f, 1.0f);
    Test.Step();
    CHECK(Test.Physics.GetMass(Long) == doctest::Approx(1000.0f + Ball).epsilon(0.01));
}

TEST_CASE(
    "Boxes, balls, capsules and height fields follow the entity's scale, and a new scale makes them again in place")
{
    const FAssetId Flat = FAssetId::New();
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    Test.Loader->AddHeightMap(Flat, FGrayImage(2, 2, {65535, 65535, 65535, 65535}));

    // A 1 m box stretched 3 times along X, plus a ball and a capsule twice as big
    const FEntity Box = Test.Make("Box", FVector(0.0f, 0.0f, 0.0f));
    Box.EditComponent<CTransformComponent>().Local.Scale = FVector(3.0f, 1.0f, 1.0f);
    Box.AddComponent<CBody3DComponent>();
    Box.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 100.0f, 100.0f)));
    const FEntity Ball = Test.Make("Ball", FVector(0.0f, 1000.0f, 0.0f));
    Ball.EditComponent<CTransformComponent>().Local.Scale = FVector(2.0f, 2.0f, 2.0f);
    Ball.AddComponent<CBody3DComponent>().GravityScale = 0.0f;
    CCollider3DComponent Raised;
    Raised.Radius = 50.0f;
    Raised.Offset = FVector(0.0f, 0.0f, 100.0f);
    Ball.AddComponent(Raised);
    const FEntity Capsule = Test.Make("Capsule", FVector(0.0f, 2000.0f, 0.0f));
    Capsule.EditComponent<CTransformComponent>().Local.Scale = FVector(2.0f, 2.0f, 2.0f);
    Capsule.AddComponent(MPhysics3DTest::MakeCapsuleCollider(25.0f, 200.0f));

    // A field of 10 by 10 m and 1 m high, scaled to 20 by 20 m and 3 m high
    const FEntity Field = Test.Make("Field", FVector(0.0f, 5000.0f, 0.0f));
    Field.EditComponent<CTransformComponent>().Local.Scale = FVector(2.0f, 2.0f, 3.0f);
    Field.AddComponent(MPhysics3DTest::MakeFieldCollider(Flat, FVector2(1000.0f, 1000.0f), FVector2(0.0f, 100.0f)));
    Test.Step();
    const float Cube = 1000.0f;
    CHECK(Test.Physics.GetMass(Box) == doctest::Approx(3.0f * Cube).epsilon(0.01));
    CHECK(
        Test.Physics.GetMass(Ball) == doctest::Approx(8.0f * 4.0f / 3.0f * LMathLibrary::Pi * 0.125f * 1000.0f).epsilon(0.01));
    const auto HitX = [&Test](float Y, float Z)
    {
        const TOptional<FHit3D> Hit = Test.Physics.CastRay(FVector(-1000.0f, Y, Z), FVector(1000.0f, Y, Z));
        return Hit.IsSet() ? Hit->Point.X : 0.0f;
    };
    CHECK(HitX(0.0f, 0.0f) == doctest::Approx(-150.0f).epsilon(0.01));
    CHECK(HitX(1000.0f, 200.0f) == doctest::Approx(-100.0f).epsilon(0.01));
    CHECK(HitX(2000.0f, 0.0f) == doctest::Approx(-50.0f).epsilon(0.01));
    const auto HitZ = [&Test](float X, float Y)
    {
        const TOptional<FHit3D> Hit = Test.Physics.CastRay(FVector(X, Y, 2000.0f), FVector(X, Y, -2000.0f));
        return Hit.IsSet() ? Hit->Point.Z : -1.0f;
    };
    CHECK(HitZ(900.0f, 5000.0f) == doctest::Approx(300.0f).epsilon(0.01));
    CHECK(HitZ(1100.0f, 5000.0f) == doctest::Approx(-1.0f));

    // A new scale makes the shapes again on the same body
    Box.EditComponent<CTransformComponent>().Local.Scale = FVector(1.0f, 1.0f, 1.0f);
    Field.EditComponent<CTransformComponent>().Local.Scale = FVector(1.0f, 1.0f, 1.0f);
    Test.Step();
    CHECK(Test.Physics.GetMass(Box) == doctest::Approx(Cube).epsilon(0.01));
    CHECK(HitZ(400.0f, 5000.0f) == doctest::Approx(100.0f).epsilon(0.01));
    CHECK(HitZ(600.0f, 5000.0f) == doctest::Approx(-1.0f));

    // The debug drawing follows the scale: the capsule is drawn 50 cm around its axis, not 25
    SDebugDrawSubsystem& Debug = Test.World->AddSubsystem<SDebugDrawSubsystem>(ETickGroup::PrePhysics);
    MDebugCategoryRegistry Categories;
    Categories.RegisterPhysics();
    Debug.AddCategories(Categories);
    Debug.SetShown(MDebugCategoryRegistry::Colliders, true);
    TArray<FDebugShape> Shapes;
    LPhysics3DDebugLibrary::AddColliderShapes(Debug, *Test.World, 1.0f, Shapes);
    float Widest = 0.0f;
    for (const FDebugShape& Shape : Shapes)
    {
        if (LMathLibrary::Abs(Shape.From.Y - 2000.0f) < 200.0f)
        {
            Widest = LMathLibrary::Max(Widest, LMathLibrary::Abs(Shape.From.Y - 2000.0f));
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
    const FEntity Crate = Test.Make("Crate", FVector(0.0f, 0.0f, 0.0f));
    Crate.AddComponent<CStaticMeshComponent>().Mesh = Small;
    Crate.AddComponent<CBody3DComponent>();
    Crate.AddComponent<CCollider3DComponent>().Shape = ECollider3DShape::Mesh;
    Test.Step();
    CHECK(Test.Physics.GetMass(Crate) == doctest::Approx(1000.0f).epsilon(0.01));
    Crate.EditComponent<CStaticMeshComponent>().Mesh = Large;
    Test.Step();
    CHECK(Test.Physics.GetMass(Crate) == doctest::Approx(8000.0f).epsilon(0.01));
}

TEST_CASE("A mesh's collision is made again when the loader has a new copy of the mesh, for every body that uses it")
{
    const FAssetId Rock = FAssetId::New();
    const MPhysics3DTest Test;
    Test.Loader->AddMeshData(Rock, MPhysics3DTest::MakeBoxes({FVector(0.0f, 0.0f, 0.0f)}, 50.0f));
    const FEntity Before = Test.Make("Before", FVector(0.0f, 0.0f, 0.0f));
    Before.AddComponent(MPhysics3DTest::MakeMeshCollider(Rock));
    Test.Step();
    const TOptional<FHit3D> Small = Test.Physics.CastRay(FVector(0.0f, 0.0f, 1000.0f), FVector(0.0f, 0.0f, -1000.0f));
    REQUIRE(Small.IsSet());
    CHECK(Small->Point.Z == doctest::Approx(50.0f).epsilon(0.001));

    // The mesh grows to twice the size: the collider made before and one made now both take it
    Test.Loader->AddMeshData(Rock, MPhysics3DTest::MakeBoxes({FVector(0.0f, 0.0f, 0.0f)}, 100.0f));
    const FEntity After = Test.Make("After", FVector(1000.0f, 0.0f, 0.0f));
    After.AddComponent(MPhysics3DTest::MakeMeshCollider(Rock));
    Test.Step();
    for (const float X : {0.0f, 1000.0f})
    {
        const TOptional<FHit3D> Large = Test.Physics.CastRay(FVector(X, 0.0f, 1000.0f), FVector(X, 0.0f, -1000.0f));
        REQUIRE(Large.IsSet());
        CHECK(Large->Point.Z == doctest::Approx(100.0f).epsilon(0.001));
    }
}

TEST_CASE("A hull of a round mesh with many points keeps fewer corners, and rests on the ground")
{
    // A ball of 50 cm from rings of points: its full hull has more edges than one hull may hold
    const FAssetId Ball = FAssetId::New();
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const TArray<FVector> Points = MPhysics3DTest::MakeBall(50.0f, 0.0f, 20, 30);
    Test.Loader->AddMeshData(Ball, MPhysics3DTest::MakeMesh(Points));
    Test.MakeGround();
    const FEntity Rock = Test.Make("Rock", FVector(0.0f, 0.0f, 200.0f));
    Rock.AddComponent<CBody3DComponent>();
    Rock.AddComponent(MPhysics3DTest::MakeMeshCollider(Ball));
    Test.Step(180);

    // Its corners are points of the ball, so it rests a little lower than the ball would
    CHECK(Test.Physics.GetShapeCount(Rock) == 1);
    CHECK(MPhysics3DTest::GetLocation(Rock).Z > 40.0f);
    CHECK(MPhysics3DTest::GetLocation(Rock).Z < 51.0f);
}

TEST_CASE("A hull of a rounded mesh of thousands of points keeps a shape")
{
    // A ball of 2,000 points on a kinematic body, which takes a hull
    const FAssetId Boulder = FAssetId::New();
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const TArray<FVector> Points = MPhysics3DTest::MakeBall(100.0f, 0.0f, 40, 50);
    Test.Loader->AddMeshData(Boulder, MPhysics3DTest::MakeMesh(Points));
    Test.MakeGround();
    const FEntity Rock = Test.Make("Rock", FVector(0.0f, 0.0f, 0.0f));
    Rock.AddComponent<CBody3DComponent>().Type = EBody3DType::Kinematic;
    Rock.AddComponent(MPhysics3DTest::MakeMeshCollider(Boulder));

    // A ball dropped on top rests on the hull, near its top
    const FEntity Ball = Test.Make("Ball", FVector(0.0f, 0.0f, 400.0f));
    Ball.AddComponent<CBody3DComponent>();
    Ball.AddComponent<FBody3DEvents>();
    Ball.AddComponent<CCollider3DComponent>().Radius = 20.0f;
    Test.Step(240);
    CHECK(MPhysics3DTest::GetLocation(Ball).Z > 100.0f);
    CHECK(Test.Physics.IsTouching(Ball, Rock));
    CHECK(Test.Physics.GetShapeCount(Rock) == 1);
}

TEST_CASE("A height field's scaled numbers say where the physics puts its top, stretched or flipped along Z")
{
    const FAssetId Flat = FAssetId::New();
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    Test.Loader->AddHeightMap(Flat, FGrayImage(2, 2, {65535, 65535, 65535, 65535}));

    // A 10 by 10 m field raised 50 cm, placed twice: scaled and flipped along Z
    CCollider3DComponent Placed = MPhysics3DTest::MakeFieldCollider(Flat, FVector2(1000.0f, 1000.0f), FVector2(0.0f, 100.0f));
    Placed.Offset = FVector(0.0f, 0.0f, 50.0f);
    const TStaticArray<float, 2> Scales = {2.0f, -1.0f};
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const FEntity Field = Test.Make("Field", FVector(0.0f, 5000.0f * static_cast<float>(Index), 0.0f));
        Field.EditComponent<CTransformComponent>().Local.Scale = FVector(1.0f, 1.0f, Scales[Index]);
        Field.AddComponent(Placed);
    }
    Test.Step();
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const CCollider3DComponent Scaled = SPhysics3DSubsystem::GetScaledCollider(Placed, FVector(1.0f, 1.0f, Scales[Index]));
        const float Y = 5000.0f * static_cast<float>(Index) + 100.0f;
        const TOptional<FHit3D> Hit = Test.Physics.CastRay(FVector(-100.0f, Y, 2000.0f), FVector(-100.0f, Y, -2000.0f));
        REQUIRE(Hit.IsSet());
        CHECK(Hit->Point.Z == doctest::Approx(Scaled.Offset.Z + Scaled.HeightRange.Y).epsilon(0.01));
    }
}
