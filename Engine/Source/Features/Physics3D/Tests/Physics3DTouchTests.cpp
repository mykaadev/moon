#include "MPhysics3DTest.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "World/Components/CTransformComponent.h"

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

    // What asks for solid things from inside of one, such as the ears of a character, meets what is around it
    const TOptional<FSolidHit> Outside = Test.Physics.FindSolid(FVector(0.0f, 0.0f, 100.0f), FVector(0.0f, 0.0f, -1000.0f));
    REQUIRE(Outside.IsSet());
    CHECK(Outside->Entity == Ground);
    CHECK(Outside->Distance == doctest::Approx(100.0f).epsilon(0.001));

    const TOptional<FHit3D> Swept = Test.Physics.CastSphere(FVector(0.0f, 0.0f, 1000.0f), FVector(0.0f, 0.0f, -1000.0f), 20.0f);
    REQUIRE(Swept.IsSet());
    CHECK(Swept->Entity == Ball);
    CHECK(Swept->Distance == doctest::Approx(830.0f).epsilon(0.001));

    CHECK(Test.Physics.OverlapSphere(FVector(0.0f, 0.0f, 100.0f), 10.0f) == TArray<FEntity>{Ball});
    CHECK(Test.Physics.OverlapSphere(FVector(0.0f, 0.0f, 500.0f), 10.0f).IsEmpty());
    CHECK(Test.Physics.OverlapBox(FVector(500.0f, 0.0f, 0.0f), FVector(100.0f, 100.0f, 100.0f), FQuat::Identity())
        == TArray<FEntity>{Ground});
}
