
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "World/Components/CTransformComponent.h"
#include "Physics3D/Types/FBody3DEvents.h"
#include "MPhysics3DTest.h"

TEST_CASE("Shifting the origin keeps bodies, velocities and touches, and bodies far from the physics origin stay exact")
{
    // A ball rests on the ground a kilometer out, and another rolls along it
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -162.0f));
    const FVector Out = FVector(100000.0f, 0.0f, 0.0f);
    const FEntity Ground = Test.Make("Ground", Out + FVector(0.0f, 0.0f, -50.0f));
    Ground.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(10000.0f, 10000.0f, 100.0f)));
    const FEntity Ball = Test.Make("Ball", Out + FVector(0.0f, 0.0f, 50.0f));
    Ball.AddComponent<CBody3DComponent>();
    Ball.AddComponent<CCollider3DComponent>().Radius = 50.0f;
    const FEntity Puck = Test.Make("Puck", Out + FVector(0.0f, 1000.0f, 20.0f));
    CBody3DComponent Sliding;
    Sliding.Velocity = FVector(100.0f, 0.0f, 0.0f);
    Sliding.bFixedRotation = true;
    Puck.AddComponent(Sliding);
    CCollider3DComponent Slippery = MPhysics3DTest::MakeBoxCollider(FVector(40.0f, 40.0f, 40.0f));
    Slippery.Friction = 0.0f;
    Puck.AddComponent(Slippery);
    BPhysics3DTestGateBehavior& Gate = Ball.AddBehavior<BPhysics3DTestGateBehavior>();
    Test.Step(120);
    REQUIRE(Test.Physics.IsTouching(Ball, Ground));
    const float PuckX = MPhysics3DTest::GetLocation(Puck).X - Out.X;

    // The game moves its origin there: every entity by -Out, and the physics' origin by Out
    Test.World->ShiftOrigin(Out);
    Test.Step(60);
    CHECK(Test.Physics.IsTouching(Ball, Ground));
    CHECK(Gate.Entered == 1);
    CHECK(Gate.Left == 0);
    CHECK(MPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(50.0f).epsilon(0.01));
    CHECK(LMathLibrary::Abs(MPhysics3DTest::GetLocation(Ball).X) < 0.1f);
    CHECK(MPhysics3DTest::GetLocation(Puck).X == doctest::Approx(PuckX + 100.0f).epsilon(0.001));
    CHECK(Puck.GetComponent<CBody3DComponent>().Velocity.X == doctest::Approx(100.0f).epsilon(0.001));

    // Ten thousand kilometers from the physics origin, a ball falls and rests as exactly as near it
    for (const FEntity Entity : {Ground, Ball, Puck})
    {
        Entity.Destroy();
    }
    Test.World->ShiftOrigin(FVector(1000000000.0f, 0.0f, 0.0f));
    const FEntity FarGround = Test.MakeGround();
    const FEntity Far = Test.Make("Far", FVector(0.0f, -1000.0f, 300.0f));
    Far.AddComponent<CBody3DComponent>();
    Far.AddComponent<FBody3DEvents>();
    Far.AddComponent<CCollider3DComponent>().Radius = 50.0f;
    Test.Step(600);
    CHECK(MPhysics3DTest::GetLocation(Far).Z == doctest::Approx(50.0f).epsilon(0.01));
    CHECK(LMathLibrary::Abs(MPhysics3DTest::GetLocation(Far).X) < 0.1f);
    CHECK(Test.Physics.IsTouching(Far, FarGround));
}

TEST_CASE("The physics' debug categories draw 3D lines: colliders from their components, contacts and velocities from "
          "the step")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    SDebugDrawSubsystem& Debug = World->AddSubsystem<SDebugDrawSubsystem>(ETickGroup::PrePhysics);
    MDebugCategoryRegistry Categories;
    Categories.RegisterPhysics();
    Debug.AddCategories(Categories);
    World->AddSubsystem<SPhysics3DSubsystem>(ETickGroup::Physics);
    const FEntity Wall = World->CreateEntity("Wall");
    Wall.AddComponent<CTransformComponent>();
    Wall.AddComponent<CCollider3DComponent>().Shape = ECollider3DShape::Box;
    const FEntity Zone = World->CreateEntity("Zone");
    Zone.AddComponent<CTransformComponent>();
    Zone.AddComponent<CCollider3DComponent>().bSensor = true;
    World->RefreshTransforms();
    TArray<FDebugShape> Shapes;
    LPhysics3DDebugLibrary::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.IsEmpty());

    Debug.SetShown(MDebugCategoryRegistry::Colliders, true);
    LPhysics3DDebugLibrary::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.Num() == 12);
    Debug.SetShown(MDebugCategoryRegistry::Triggers, true);
    Shapes.Clear();
    LPhysics3DDebugLibrary::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.Num() == 12 + 3 * 24);
    for (const FDebugShape& Shape : Shapes)
    {
        CHECK(Shape.Type == EDebugShape::Line3D);
    }

    // A moving body draws where it goes
    const FEntity Probe = World->CreateEntity("Probe");
    Probe.AddComponent<CTransformComponent>();
    Probe.EditComponent<CTransformComponent>().Local.Location = FVector(0.0f, 1000.0f, 0.0f);
    Probe.AddComponent<CBody3DComponent>().Velocity = FVector(100.0f, 0.0f, 0.0f);
    Debug.SetShown(MDebugCategoryRegistry::Velocities, true);
    World->FixedUpdate(1.0f / 60.0f);
    bool bVelocity = false;
    for (const FDebugShape& Shape : Debug.GetShapes())
    {
        bVelocity =
            bVelocity || (Shape.Type == EDebugShape::Line3D && Shape.To.X - Shape.From.X == doctest::Approx(25.0f));
    }
    CHECK(bVelocity);

    // A collider on a layer other than Default draws in that layer's hue
    const FColor Static = Debug.FindCategory(MDebugCategoryRegistry::Colliders)->Color;
    Debug.SetShown(MDebugCategoryRegistry::Triggers, false);
    Wall.EditComponent<CCollider3DComponent>().Layer = "Vehicle";
    World->FixedUpdate(1.0f / 60.0f);
    Shapes.Clear();
    LPhysics3DDebugLibrary::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    REQUIRE(Shapes.Num() == 12);
    CHECK(Shapes[0].Color != Static);
}

TEST_CASE("The physics gives the same result, to the bit, with workers and without")
{
    // A pile of balls falling onto the ground, enough bodies for Box3D to split its work
    const auto Run = [](MJobSystem* Jobs)
    {
        MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f), Jobs);
        Test.MakeGround();
        TArray<FEntity> Balls;
        for (int32 Index = 0; Index < SPhysics3DSubsystem::WorkToSplit; ++Index)
        {
            const FEntity Ball = Test.Make("Ball",
                FVector(static_cast<float>(Index % 10) * 60.0f - 300.0f,
                    static_cast<float>((Index / 10) % 10) * 60.0f - 300.0f,
                    100.0f + static_cast<float>(Index / 100) * 70.0f));
            Ball.AddComponent<CBody3DComponent>();
            Ball.AddComponent<CCollider3DComponent>().Radius = 25.0f + static_cast<float>(Index % 3);
            Balls.Add(Ball);
        }
        Test.Step(45);
        TArray<FVector> Locations;
        for (const FEntity Ball : Balls)
        {
            Locations.Add(MPhysics3DTest::GetLocation(Ball));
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
    // Eight meshes: static ones collide on triangles, a falling one on one hull
    const auto Run = [](MJobSystem* Jobs)
    {
        MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f), Jobs);
        Test.MakeGround(-1000.0f);
        TArray<float> Found;
        TArray<FEntity> Falling;
        for (int32 Index = 0; Index < 8; ++Index)
        {
            const FAssetId Mesh = FAssetId::New();
            const float Half = 20.0f + 5.0f * static_cast<float>(Index);
            Test.Loader->AddMeshData(
                Mesh, MPhysics3DTest::MakeBoxes({FVector(-Half * 2.0f, 0.0f, 0.0f), FVector(Half * 2.0f, 0.0f, 0.0f)}, Half));
            const float X = static_cast<float>(Index) * 500.0f;
            const FEntity Still = Test.Make("Still", FVector(X, 0.0f, 0.0f));
            Still.AddComponent(MPhysics3DTest::MakeMeshCollider(Mesh));
            const FEntity Fall = Test.Make("Fall", FVector(X, 2000.0f, 0.0f));
            Fall.AddComponent<CBody3DComponent>();
            Fall.AddComponent(MPhysics3DTest::MakeMeshCollider(Mesh));
            Falling.Add(Fall);
        }
        Test.Step();

        // The triangles leave the gap in the middle open; the hull fills it
        for (int32 Index = 0; Index < 8; ++Index)
        {
            const float X = static_cast<float>(Index) * 500.0f;
            Found.Add(Test.Physics.CastRay(FVector(X, 0.0f, 500.0f), FVector(X, 0.0f, -500.0f)).IsSet() ? 1.0f : 0.0f);
            Found.Add(Test.Physics.GetMass(Falling[Index]));
        }
        Test.Step(30);
        for (const FEntity Fall : Falling)
        {
            Found.Add(MPhysics3DTest::GetLocation(Fall).Z);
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

TEST_CASE(
    "Benchmark: 20,000 static boxes and 300 falling balls; the take costs what changed, and nothing once all rests")
{
    // Fewer in Debug, whose checks make each entity far slower
    const int32 Statics = ENGINE_BUILD_DEBUG ? 2000 : 20000;
    MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    Test.MakeGround();
    for (int32 Index = 0; Index < Statics; ++Index)
    {
        const FEntity Box = Test.Make("Box",
            FVector(static_cast<float>(Index % 200) * 200.0f - 20000.0f, static_cast<float>(Index / 200) * 200.0f - 10000.0f,
                -1000.0f));
        Box.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 100.0f, 100.0f)));
    }
    for (int32 Index = 0; Index < 300; ++Index)
    {
        const FEntity Ball = Test.Make("Ball",
            FVector(static_cast<float>(Index % 20) * 150.0f - 1500.0f, static_cast<float>(Index / 20) * 150.0f - 1100.0f,
                100.0f));
        Ball.AddComponent<CBody3DComponent>();
        Ball.AddComponent<CCollider3DComponent>().Radius = 25.0f;
    }
    const uint64 Start = LTraceLibrary::Now();
    Test.Step();
    const double FirstStep = static_cast<double>(LTraceLibrary::Now() - Start) / 1000000.0;
    CHECK(Test.Physics.GetBodyCount() == Statics + 301);

    const double Falling = Test.MeasureZone("Physics3D.Take", 20);
    const uint64 Landing = LTraceLibrary::Now();
    Test.Step(40);
    const double Landed = static_cast<double>(LTraceLibrary::Now() - Landing) / 1000000.0 / 40.0;
    const double Writing = Test.MeasureZone("Physics3D.Write", 60);
    Test.Step(180);
    const double Resting = Test.MeasureZone("Physics3D.Take", 60);
    CHECK(Test.Physics.GetTakenCount() == 0);
    MESSAGE("First step " << FirstStep << " ms; take while falling " << Falling << " ms, a step while the balls land "
                          << Landed << " ms, write while settling " << Writing << " ms, take at rest " << Resting
                          << " ms");
}
