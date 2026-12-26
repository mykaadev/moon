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