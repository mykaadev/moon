#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Types/FBody3DEvents.h"
#include "World/Components/CTransformComponent.h"
#include "MPhysics3DTest.h"

TEST_CASE("A dynamic body falls with the Moon's gravity, in centimeters, and rests on a static box")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -162.0f));
    const FEntity Ground = Test.MakeGround();
    const FEntity Ball = Test.Make("Ball", FVector(0.0f, 0.0f, 500.0f));
    Ball.AddComponent<CBody3DComponent>();
    Ball.AddComponent<FBody3DEvents>();
    Ball.AddComponent<CCollider3DComponent>().Radius = 50.0f;

    // One second of free fall: z = 500 - 162 / 2, within the error of stepping
    Test.Step(60);
    CHECK(MPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(500.0f - 81.0f).epsilon(0.01));
    CHECK(Ball.GetComponent<CBody3DComponent>().Velocity.Z == doctest::Approx(-162.0f).epsilon(0.01));

    // Then it rests on the ground: its center one radius above the top
    Test.Step(360);
    CHECK(MPhysics3DTest::GetLocation(Ball).Z == doctest::Approx(50.0f).epsilon(0.02));
    CHECK(LMathLibrary::Abs(MPhysics3DTest::GetLocation(Ball).X) < 0.1f);
    CHECK(LMathLibrary::Abs(MPhysics3DTest::GetLocation(Ball).Y) < 0.1f);
    CHECK(Test.Physics.IsTouching(Ball, Ground));
    CHECK(MPhysics3DTest::GetLocation(Ground).Z == doctest::Approx(-50.0f));

    // Water and the like ask for what lies loose, and push it: a force of twice its weight lifts it as fast as it fell
    CHECK_FALSE(Test.Physics.FindLooseBody(Ground).IsSet());
    const FLooseBody Loose = Test.Physics.FindLooseBody(Ball).GetValue();
    CHECK(Loose.bRests);
    CHECK((Loose.Max - Loose.Min).Equals(FVector(100.0f, 100.0f, 100.0f), 0.1f));
    for (int32 Index = 0; Index < 60; ++Index)
    {
        Test.Physics.AddForceAt(Ball, FVector(0.0f, 0.0f, 2.0f * 162.0f * Loose.Mass), Loose.Middle);
        Test.Step();
    }
    CHECK(Ball.GetComponent<CBody3DComponent>().Velocity.Z == doctest::Approx(162.0f).epsilon(0.02));
}

TEST_CASE("Bodies follow their entities: switched off, destroyed or changed")
{
    const MPhysics3DTest Test;
    const FEntity Rock = Test.Make("Rock", FVector(0.0f, 0.0f, 0.0f));
    Rock.AddComponent<CCollider3DComponent>();
    const FEntity Probe = Test.Make("Probe", FVector(500.0f, 0.0f, 0.0f));
    Probe.AddComponent<CBody3DComponent>().Velocity = FVector(10.0f, 0.0f, 0.0f);
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 2);

    // A changed collider makes the body again, where the entity is now, at its speed
    Probe.AddComponent<CCollider3DComponent>().Radius = 30.0f;
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 2);
    CHECK(Probe.GetComponent<CBody3DComponent>().Velocity.X == doctest::Approx(10.0f));
    CHECK(Test.Physics.OverlapSphere(FVector(500.0f, 0.0f, 0.0f), 1.0f) == TArray<FEntity>{Probe});

    // A switched off entity keeps its body, out of the physics world until it is switched on
    Rock.SetActive(false);
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 2);
    CHECK(Test.Physics.OverlapSphere({}, 1.0f).IsEmpty());
    Rock.SetActive(true);
    Probe.Destroy();
    Test.Step();
    CHECK(Test.Physics.GetBodyCount() == 1);
    CHECK(Test.Physics.OverlapSphere({}, 1.0f) == TArray<FEntity>{Rock});
}

TEST_CASE("What rests on a floor without a body falls when the floor moves away, listened to or not")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const FEntity Trapdoor = Test.MakeGround();
    const FEntity Crate = Test.Make("Crate", FVector(0.0f, 0.0f, 50.0f));
    const FEntity Heard = Test.Make("Heard", FVector(500.0f, 0.0f, 50.0f));
    Heard.AddComponent<FBody3DEvents>();
    const FEntity Apart = Test.Make("Apart", FVector(0.0f, 9000.0f, 50.0f));
    const FEntity Shelf = Test.Make("Shelf", FVector(0.0f, 9000.0f, -50.0f));
    Shelf.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 100.0f, 100.0f)));
    for (const FEntity Entity : {Crate, Heard, Apart})
    {
        Entity.AddComponent<CBody3DComponent>();
        Entity.AddComponent<CCollider3DComponent>().Shape = ECollider3DShape::Box;
    }
    Test.Step(120);
    REQUIRE(Test.IsAsleep(Crate));
    REQUIRE(Test.IsAsleep(Heard));
    REQUIRE(Test.Physics.IsTouching(Heard, Trapdoor));

    // Half a second of free fall is 122.5 cm; what lies on another floor sleeps on
    Trapdoor.EditComponent<CTransformComponent>().Local.Location.X = 20000.0f;
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Crate).Z == doctest::Approx(50.0f - 122.5f).epsilon(0.05));
    CHECK(MPhysics3DTest::GetLocation(Heard).Z == doctest::Approx(50.0f - 122.5f).epsilon(0.05));
    CHECK_FALSE(Test.Physics.IsTouching(Heard, Trapdoor));
    CHECK(Test.IsAsleep(Apart));
}

TEST_CASE("A kinematic body moved by its transform carries what rests on it; a teleport sets it there")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const FEntity Platform = Test.Make("Platform", FVector(0.0f, 0.0f, -50.0f));
    Platform.AddComponent<CBody3DComponent>().Type = EBody3DType::Kinematic;
    CCollider3DComponent Rough = MPhysics3DTest::MakeBoxCollider(FVector(2000.0f, 2000.0f, 100.0f));
    Rough.Friction = 1.0f;
    Platform.AddComponent(Rough);
    const FEntity Crate = Test.Make("Crate", FVector(0.0f, 0.0f, 50.0f));
    Crate.AddComponent<CBody3DComponent>();
    Rough.Size = FVector(100.0f, 100.0f, 100.0f);
    Crate.AddComponent(Rough);
    Test.Step(60);

    // Moved a little each step, it sweeps there: the crate rides along
    for (int32 Index = 0; Index < 60; ++Index)
    {
        Platform.EditComponent<CTransformComponent>().Local.Location.X += 2.0f;
        Test.Step();
    }
    CHECK(MPhysics3DTest::GetLocation(Platform).X == doctest::Approx(120.0f));
    CHECK(MPhysics3DTest::GetLocation(Crate).X == doctest::Approx(120.0f).epsilon(0.05));

    // Left alone, it stays where it was sent, with the speed gameplay gave it
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Platform).X == doctest::Approx(120.0f));
    CHECK(Platform.GetComponent<CBody3DComponent>().Velocity.X == doctest::Approx(0.0f));
    CHECK(Test.Physics.OverlapBox(FVector(1050.0f, 0.0f, -50.0f), FVector(50.0f, 50.0f, 50.0f), FQuat::Identity())
        == TArray<FEntity>{Platform});

    // A teleport sets it there: nothing is carried, so the crate stays and falls off
    Platform.EditComponent<CTransformComponent>().Local.Location.X = 5000.0f;
    Platform.EditComponent<CTransformComponent>().bTeleport = true;
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Crate).X == doctest::Approx(120.0f).epsilon(0.05));
    CHECK(MPhysics3DTest::GetLocation(Crate).Z < 0.0f);
}

TEST_CASE("The same scene, changed the same way, gives the same result to the bit")
{
    const auto Run = []()
    {
        MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
        Test.MakeGround();
        const FEntity Paddle = Test.Make("Paddle", FVector(-400.0f, 0.0f, 40.0f));
        Paddle.AddComponent<CBody3DComponent>().Type = EBody3DType::Kinematic;
        Paddle.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(40.0f, 800.0f, 80.0f)));
        TArray<FEntity> Balls;
        for (int32 Index = 0; Index < 60; ++Index)
        {
            const FEntity Ball = Test.Make("Ball",
                FVector(static_cast<float>(Index % 6) * 60.0f - 150.0f, static_cast<float>(Index / 6) * 60.0f - 300.0f,
                    100.0f));
            Ball.AddComponent<CBody3DComponent>();
            Ball.AddComponent<CCollider3DComponent>().Radius = 25.0f;
            Balls.Add(Ball);
        }
        for (int32 Step = 0; Step < 180; ++Step)
        {
            Paddle.EditComponent<CTransformComponent>().Local.Location.X += 3.0f;
            if (Step == 30)
            {
                Balls[3].EditComponent<CBody3DComponent>().LinearDamping = 2.0f;
                Balls[4].EditComponent<CCollider3DComponent>().Radius = 20.0f;
                Balls[5].SetActive(false);
            }
            if (Step == 60)
            {
                Balls[5].SetActive(true);
                Balls[6].EditComponent<CBody3DComponent>().Type = EBody3DType::Kinematic;
            }
            Test.Step();
        }
        TArray<FVector> Locations;
        for (const FEntity Ball : Balls)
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
