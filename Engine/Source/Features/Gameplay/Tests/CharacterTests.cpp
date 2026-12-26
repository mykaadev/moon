
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MGameplayTest.h"

TEST_CASE("A character jumps to its height at any step rate and gravity")
{
    for (const int32 StepsPerSecond : {30, 60, 120})
    {
        for (const float Gravity : {980.0f, 162.0f})
        {
            CAPTURE(StepsPerSecond);
            CAPTURE(Gravity);
            const MGameplayTest Test(StepsPerSecond, Gravity);
            Test.MakeGround();
            BCharacterBehavior& Character = Test.MakeCharacter({});
            Test.Step(5);
            REQUIRE(Character.IsOnGround());

            Character.Jump();
            float Highest = 0.0f;
            for (int32 Index = 0; Index < StepsPerSecond * 4; ++Index)
            {
                Test.Step();
                Highest = LMathLibrary::Max(Highest, MGameplayTest::GetLocation(Character).Z);
            }

            // Between two steps it can be a little higher than at either
            CHECK(Highest == doctest::Approx(130.0f).epsilon(0.008));
            CHECK(Character.IsOnGround());
        }
    }
}

TEST_CASE("A jump just after a ledge, or just before landing, still counts")
{
    const MGameplayTest Test;
    Test.MakeGround();
    Test.MakeBox(FVector(0.0f, 0.0f, 250.0f), FVector(200.0f, 200.0f, 100.0f));
    for (const int32 Late : {3, 12})
    {
        CAPTURE(Late);
        BCharacterBehavior& Character = Test.MakeCharacter(FVector(0.0f, 0.0f, 300.0f));
        Test.Step(5);
        Character.Move(FVector(1.0f, 0.0f, 0.0f));
        while (Character.IsOnGround())
        {
            Test.Step();
        }
        Test.Step(Late);
        Character.Jump();
        Test.Step();
        CHECK((Character.GetVelocity().Z > 0.0f) == (Late == 3));
        Character.GetEntity().Destroy();
    }

    BCharacterBehavior& Faller = Test.MakeCharacter(FVector(1000.0f, 0.0f, 100.0f));
    while (MGameplayTest::GetLocation(Faller).Z > 20.0f)
    {
        Test.Step();
    }
    Faller.Jump();
    Test.Step(6);
    CHECK(Faller.GetVelocity().Z > 0.0f);
}

TEST_CASE("A character rides a lift and a turning platform, also over an origin shift")
{
    // By its transform, as a script moves it, and by its velocity
    for (const bool bByTransform : {true, false})
    {
        CAPTURE(bByTransform);
        const MGameplayTest Test;
        const FEntity Platform = Test.MakeBox(FVector(0.0f, 0.0f, -10.0f), FVector(600.0f, 600.0f, 20.0f), EBody3DType::Kinematic);
        BCharacterBehavior& Character = Test.MakeCharacter(FVector(100.0f, 0.0f, 0.0f));
        Test.Step(5);
        REQUIRE(Character.IsOnGround());

        // Up and to the side at 60 and 120 cm/s, and 90 degrees in a second
        for (int32 Index = 0; Index < 60; ++Index)
        {
            if (bByTransform)
            {
                FTransform& Local = Platform.EditComponent<CTransformComponent>().Local;
                FRotator Turn;
                Turn.Yaw = static_cast<float>(Index + 1) * 1.5f;
                Local.Location += FVector(0.0f, 2.0f, 1.0f);
                Local.Rotation = Turn.ToQuat();
            }
            else
            {
                Platform.EditComponent<CBody3DComponent>().Velocity = FVector(0.0f, 120.0f, 60.0f);
                Platform.EditComponent<CBody3DComponent>().AngularVelocity = FVector(0.0f, 0.0f, 90.0f);
            }
            if (Index == 30)
            {
                Test.World->ShiftOrigin(FVector(5000.0f, 0.0f, 0.0f));
            }
            Test.Step();
            REQUIRE(Character.IsOnGround());
        }

        // A quarter turn took it from in front of the middle to the right of it, and it turned along
        const FVector Feet = MGameplayTest::GetLocation(Character);
        CHECK(Feet.X == doctest::Approx(-5000.0f).epsilon(0.001));
        CHECK(Feet.Y == doctest::Approx(220.0f).epsilon(0.02));
        CHECK(Feet.Z == doctest::Approx(60.0f).epsilon(0.03));
        CHECK(Character.GetEntity().ComputeWorldTransform().Rotation.ToRotator().Yaw == doctest::Approx(90.0f).epsilon(0.02));
        CHECK(Character.GetVelocity().Length() < 1.0f);
    }
}

TEST_CASE("A character that was off does not jump by what its platform moved meanwhile")
{
    const MGameplayTest Test;
    const FEntity Platform = Test.MakeBox(FVector(0.0f, 0.0f, -10.0f), FVector(2000.0f, 2000.0f, 20.0f), EBody3DType::Kinematic);
    BCharacterBehavior& Character = Test.MakeCharacter({});
    Test.Step(5);
    Platform.EditComponent<CBody3DComponent>().Velocity = FVector(300.0f, 0.0f, 0.0f);
    Character.SetEnabled(false);
    Test.Step(60);
    const float Before = MGameplayTest::GetLocation(Character).X;
    Character.SetEnabled(true);
    Test.Step(2);
    CHECK(LMathLibrary::Abs(MGameplayTest::GetLocation(Character).X - Before) < 11.0f);
}

TEST_CASE("A character falls when what it stands on goes away")
{
    const MGameplayTest Test;
    const FEntity Box = Test.MakeBox(FVector(0.0f, 0.0f, 250.0f), FVector(200.0f, 200.0f, 100.0f));
    const BCharacterBehavior& Character = Test.MakeCharacter(FVector(0.0f, 0.0f, 300.0f));
    Test.Step(5);
    REQUIRE(Character.GetGround() == Box);
    Box.Destroy();
    Test.Step(10);
    CHECK(!Character.IsOnGround());
    CHECK(MGameplayTest::GetLocation(Character).Z < 290.0f);
}

TEST_CASE("A character pushes a crate it can move, and not one too heavy for it")
{
    for (const float Density : {100.0f, 1000.0f})
    {
        CAPTURE(Density);
        const MGameplayTest Test;
        Test.MakeGround();
        const FEntity Crate = Test.MakeBox(FVector(200.0f, 0.0f, 50.0f), FVector(100.0f, 100.0f, 100.0f), EBody3DType::Dynamic);
        Crate.EditComponent<CCollider3DComponent>().Density = Density;
        BCharacterBehavior& Character = Test.MakeCharacter({});
        Character.Move(FVector(1.0f, 0.0f, 0.0f));
        Test.Step(120);
        const float Moved = Crate.ComputeWorldTransform().Location.X - 200.0f;
        CHECK(Moved >= 0.0f);
        CHECK((Moved > 100.0f) == (Density == 100.0f));
    }
}

TEST_CASE("What moves into a character pushes it aside, and never through the floor")
{
    const MGameplayTest Test;
    Test.MakeGround();
    const FEntity Door = Test.MakeBox(FVector(-200.0f, 0.0f, 100.0f), FVector(20.0f, 300.0f, 200.0f), EBody3DType::Kinematic);
    Door.EditComponent<CBody3DComponent>().Velocity = FVector(100.0f, 0.0f, 0.0f);
    const BCharacterBehavior& Pushed = Test.MakeCharacter({});
    Test.Step(180);

    // The door is at 100 with its face at 110, and the capsule is 35 wide; the door is one step ahead
    CHECK(MGameplayTest::GetLocation(Pushed).X > 140.0f);
    CHECK(Pushed.IsOnGround());

    const FEntity Lift = Test.MakeBox(FVector(1000.0f, 0.0f, 250.0f), FVector(200.0f, 200.0f, 20.0f), EBody3DType::Kinematic);
    const BCharacterBehavior& Crushed = Test.MakeCharacter(FVector(1000.0f, 0.0f, 0.0f));
    Lift.EditComponent<CBody3DComponent>().Velocity = FVector(0.0f, 0.0f, -100.0f);
    Test.Step(120);
    CHECK(MGameplayTest::GetLocation(Crushed).Z > -5.0f);
}
