#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Types/FBody3DEvents.h"
#include "World/Components/CTransformComponent.h"
#include "MPhysics3DTest.h"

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
