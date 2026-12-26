#include "Gameplay/Movers/Behaviors/BMoverBehavior.h"
#include "Gameplay/Movers/Behaviors/BSpinnerBehavior.h"
#include "World/Components/CTransformComponent.h"
#include "MGameplayTest.h"

TEST_CASE("Gameplay - a mover arrives on time, waits and comes back, also after the origin moved")
{
    for (const char* const Parent : {"None", "Moves", "Name Only"})
    {
        CAPTURE(Parent);
        const MGameplayTest Test;
        const FEntity Platform = Test.Make("Platform", FVector(100.0f, 0.0f, 0.0f));
        if (FStringView(Parent) == "Moves")
        {
            Platform.SetParent(Test.Make(Parent, FVector(0.0f, 50.0f, 0.0f)));
        }
        else if (FStringView(Parent) == "Name Only")
        {
            Platform.SetParent(Test.World->CreateEntity(Parent));
        }
        const FVector Start = Platform.ComputeWorldTransform().Location;
        BMoverBehavior& Mover = Platform.AddBehavior<BMoverBehavior>();
        MGameplayTest::Set(Mover, "TravelTime = 1.0\nWaitTime = 0.5\nEndOffset = [0, 0, 200]");

        // It waits at the start, then goes up for a second
        Test.Step(30);
        CHECK(MGameplayTest::GetLocation(Mover).Equals(Start));
        Test.Step(30);
        CHECK(MGameplayTest::GetLocation(Mover).Z == doctest::Approx(Start.Z + 100.0f).epsilon(0.01));

        const FVector Offset = FVector(1000.0f, 0.0f, 100.0f);
        Test.World->ShiftOrigin(Offset);
        Test.Step(30);
        CHECK(MGameplayTest::GetLocation(Mover).Equals(Start - Offset + FVector(0.0f, 0.0f, 200.0f), 0.1f));
        Test.Step(30 + 60);
        CHECK(MGameplayTest::GetLocation(Mover).Equals(Start - Offset, 0.1f));

        // A hundred rounds of 3 seconds later it is still on time
        Test.Step(100 * 180 + 60);
        CHECK(MGameplayTest::GetLocation(Mover).Z == doctest::Approx(Start.Z).epsilon(0.02));
    }
}

TEST_CASE("Gameplay - a mover that does not loop goes where code sends it, and turns back on the way")
{
    const MGameplayTest Test;
    BMoverBehavior& Door = Test.Make("Door", {}).AddBehavior<BMoverBehavior>();
    MGameplayTest::Set(Door, "TravelTime = 1.0\nEndOffset = [200, 0, 0]\nbLoops = false");
    Test.Step(60);
    CHECK(MGameplayTest::GetLocation(Door).X == 0.0f);
    Door.GoToEnd();
    Test.Step(60);
    CHECK(MGameplayTest::GetLocation(Door).X == doctest::Approx(200.0f));
    Test.Step(60);
    CHECK(MGameplayTest::GetLocation(Door).X == doctest::Approx(200.0f));
    Door.GoToStart();
    Test.Step(30);
    CHECK(MGameplayTest::GetLocation(Door).X == doctest::Approx(100.0f).epsilon(0.01));
    Door.GoToEnd();
    Test.Step(30);
    CHECK(MGameplayTest::GetLocation(Door).X == doctest::Approx(200.0f));
}

TEST_CASE("Gameplay - a mover goes where code sent it before its first step")
{
    const MGameplayTest Test;
    BMoverBehavior& Door = Test.Make("Door", {}).AddBehavior<BMoverBehavior>();
    MGameplayTest::Set(Door, "TravelTime = 1.0\nEndOffset = [200, 0, 0]\nbLoops = false");
    BMoverBehavior& Gate = Test.Make("Gate", {}).AddBehavior<BMoverBehavior>();
    MGameplayTest::Set(Gate, "TravelTime = 1.0\nEndOffset = [200, 0, 0]\nbLoops = false\nStartProgress = 1.0");
    Door.GoToEnd();
    Gate.GoToStart();
    Test.Step(30);
    CHECK(MGameplayTest::GetLocation(Door).X == doctest::Approx(100.0f).epsilon(0.01));
    CHECK(MGameplayTest::GetLocation(Gate).X == doctest::Approx(100.0f).epsilon(0.01));
    Test.Step(60);
    CHECK(MGameplayTest::GetLocation(Door).X == doctest::Approx(200.0f));
    CHECK(MGameplayTest::GetLocation(Gate).X == doctest::Approx(0.0f));
}

TEST_CASE("Gameplay - a lift of two boxes carries a crate up, and turns it along while it spins")
{
    const MGameplayTest Test;
    const FEntity Lift = Test.Make("Lift", {});
    for (const float Side : {-100.0f, 100.0f})
    {
        const FEntity Half = Test.MakeBox(FVector(Side, 0.0f, -10.0f), FVector(200.0f, 400.0f, 20.0f), EBody3DType::Kinematic);
        Half.SetParent(Lift);
    }
    MGameplayTest::Set(Lift.AddBehavior<BMoverBehavior>(), "TravelTime = 2.0\nWaitTime = 0.5\nEndOffset = [0, 0, 300]");
    MGameplayTest::Set(Lift.AddBehavior<BSpinnerBehavior>(), "TurnRate = [0, 0, 45]");
    const FEntity Crate = Test.MakeBox(FVector(100.0f, 0.0f, 30.0f), FVector(60.0f, 60.0f, 60.0f), EBody3DType::Dynamic);
    Test.Step(60);
    const FVector Halfway = Crate.ComputeWorldTransform().Location;
    CHECK(Halfway.Z > 30.0f);
    Test.Step(90);
    const FVector Top = Crate.ComputeWorldTransform().Location;
    CHECK(Top.Z == doctest::Approx(330.0f).epsilon(0.02));

    // 2.5 seconds at 45 degrees a second, so it went from the front to the right and a little behind
    CHECK(Top.Y > 70.0f);
    CHECK(FVector2(Top.X, Top.Y).Length() == doctest::Approx(100.0f).epsilon(0.15));
}

TEST_CASE("Gameplay - a mover that appears during play at the end of its way hits nothing between")
{
    const MGameplayTest Test;
    Test.MakeGround();
    const FEntity Crate = Test.MakeBox(FVector(300.0f, 0.0f, 30.0f), FVector(60.0f, 60.0f, 60.0f), EBody3DType::Dynamic);
    Test.Step(30);
    const FVector Before = Crate.ComputeWorldTransform().Location;
    const FEntity Door = Test.MakeBox(FVector(0.0f, 0.0f, 100.0f), FVector(50.0f, 200.0f, 190.0f), EBody3DType::Kinematic);
    MGameplayTest::Set(Door.AddBehavior<BMoverBehavior>(), "EndOffset = [600, 0, 0]\nStartProgress = 1.0");
    Test.Step(10);
    CHECK(Door.ComputeWorldTransform().Location.X == doctest::Approx(600.0f));
    CHECK((Crate.ComputeWorldTransform().Location - Before).Length() < 1.0f);
}

TEST_CASE("Gameplay - a spinner turns a tilted thing about its own axis")
{
    const MGameplayTest Test;
    const FEntity Fan = Test.Make("Fan", {});
    FRotator Tilt;
    Tilt.Roll = 90.0f;
    Fan.EditComponent<CTransformComponent>().Local.Rotation = Tilt.ToQuat();
    const FVector Axis = Tilt.ToQuat().RotateVector(FVector::Up());
    MGameplayTest::Set(Fan.AddBehavior<BSpinnerBehavior>(), "TurnRate = [0, 0, 180]");
    Test.Step(30);
    const FQuat Turned = Fan.ComputeWorldTransform().Rotation;
    CHECK(Turned.RotateVector(FVector::Up()).Equals(Axis, 0.001f));
    const FVector Expected = Tilt.ToQuat().RotateVector(FVector::Right());
    CHECK(Turned.RotateVector(FVector::Forward()).Equals(Expected, 0.001f));
}