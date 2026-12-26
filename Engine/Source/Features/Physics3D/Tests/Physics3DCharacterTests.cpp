
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MPhysics3DTest.h"

// A capsule of 35 by 180 cm that MoveCharacter moves, as a behavior would each fixed step
class MCharacterTest final
{
public: // Functions
    /** Constructor */
    MCharacterTest(MPhysics3DTest& InTest, const FVector& Feet)
        : Test(InTest)
    {
        Move.Location = Feet + FVector::Up() * 90.0f;
        Test.Step();
    }

    /** A static box of Size whose middle is at Location, turned by Pitch degrees about the right axis */
    static FEntity MakeBox(const MPhysics3DTest& Test, const FVector& Location, const FVector& Size, float Pitch = 0.0f)
    {
        const FEntity Box = Test.Make("Box", Location);
        FRotator Turn;
        Turn.Pitch = Pitch;
        Box.EditComponent<CTransformComponent>().Local.Rotation = Turn.ToQuat();
        CCollider3DComponent& Collider = Box.AddComponent<CCollider3DComponent>();
        Collider.Shape = ECollider3DShape::Box;
        Collider.Size = Size;
        return Box;
    }

    /** Walks at Velocity for Steps steps; in the air it falls */
    void Walk(const FVector& Velocity, int32 Steps)
    {
        for (int32 Index = 0; Index < Steps; ++Index)
        {
            const float Fall = Move.bOnGround ? 0.0f : Move.Velocity.Z - 980.0f / 60.0f;
            const bool bDrifts = !Move.bOnGround && Velocity == FVector::Zero();
            Move.Velocity = bDrifts ? Move.Velocity : Velocity;
            Move.Velocity.Z = Fall;
            Moved = Test.Physics.MoveCharacter(Move, 1.0f / 60.0f);
            Move.Location = Moved.Location;
            Move.Velocity = Moved.Velocity;
            Move.bOnGround = Moved.Ground.IsValid();
            LeftGround = LeftGround || !Move.bOnGround;
        }
    }

    /** Jumps up at Speed while it goes sideways at Velocity */
    void Jump(const FVector& Velocity, float Speed)
    {
        Move.bOnGround = false;
        Move.Velocity.Z = Speed;
        Walk(Velocity, 1);
    }

    /** Where the feet are */
    [[nodiscard]] FVector GetFeet() const { return Move.Location - FVector::Up() * 90.0f; }

public: // Variables
    /** The world it walks in */
    MPhysics3DTest& Test;

    /** What it asks for next */
    FCharacterMove3D Move;

    /** What the last step gave */
    FCharacterMoved3D Moved;

    /** True once a step ended in the air */
    bool LeftGround = false;
};

TEST_CASE("Physics3D - a character falls, lands and walks at its speed")
{
    MPhysics3DTest Test;
    const FEntity Ground = Test.MakeGround();
    MCharacterTest Walker(Test, FVector(0.0f, 0.0f, 100.0f));
    Walker.Walk({}, 60);
    REQUIRE(Walker.Move.bOnGround);
    CHECK(Walker.Moved.Ground == Ground);
    CHECK(Walker.Moved.GroundNormal.Z == doctest::Approx(1.0f));
    CHECK(Walker.GetFeet().Z == doctest::Approx(0.0f).epsilon(0.01).scale(100.0));

    Walker.Walk(FVector(300.0f, 400.0f, 0.0f), 60);
    CHECK(Walker.GetFeet().X == doctest::Approx(300.0f).epsilon(0.01));
    CHECK(Walker.GetFeet().Y == doctest::Approx(400.0f).epsilon(0.01));
    CHECK(Walker.Move.Velocity.Length() == doctest::Approx(500.0f).epsilon(0.001));
}

TEST_CASE("Physics3D - a wall stops a character, which slides along it")
{
    MPhysics3DTest Test;
    Test.MakeGround();
    const FEntity Wall = MCharacterTest::MakeBox(Test, FVector(200.0f, 0.0f, 150.0f), FVector(100.0f, 4000.0f, 300.0f));
    MCharacterTest Walker(Test, {});
    Walker.Walk(FVector(400.0f, 200.0f, 0.0f), 60);

    // The wall's face is at 150, and the capsule is 35 wide
    CHECK(Walker.GetFeet().X == doctest::Approx(115.0f).epsilon(0.01));
    CHECK(Walker.GetFeet().Y == doctest::Approx(200.0f).epsilon(0.02));
    CHECK(Walker.Move.bOnGround);
    CHECK(Walker.Moved.Touches.ContainsByPredicate([Wall](const FHit3D& Touch)
    {
        return Touch.Entity == Wall && Touch.Normal.X < -0.99f;
    }));
}

TEST_CASE("Physics3D - a character walks up a step it can climb, and no higher one")
{
    MPhysics3DTest Test;
    Test.MakeGround();
    MCharacterTest::MakeBox(Test, FVector(300.0f, 0.0f, 15.0f), FVector(400.0f, 400.0f, 30.0f));
    MCharacterTest::MakeBox(Test, FVector(300.0f, 1000.0f, 25.0f), FVector(400.0f, 400.0f, 50.0f));

    for (const float Speed : {60.0f, 200.0f, 600.0f})
    {
        CAPTURE(Speed);
        MCharacterTest Low(Test, FVector(0.0f, 0.0f, 1.0f));
        Low.Walk(FVector(Speed, 0.0f, 0.0f), static_cast<int32>(60.0f * 250.0f / Speed));
        CHECK(Low.GetFeet().Z == doctest::Approx(30.0f).epsilon(0.03));
        CHECK(Low.GetFeet().X == doctest::Approx(250.0f).epsilon(0.05));

        MCharacterTest High(Test, FVector(0.0f, 1000.0f, 1.0f));
        High.Walk(FVector(Speed, 0.0f, 0.0f), static_cast<int32>(60.0f * 250.0f / Speed));
        CHECK(High.GetFeet().Z == doctest::Approx(0.0f).epsilon(0.01).scale(100.0));
        CHECK(High.GetFeet().X < 70.0f);
    }
}

TEST_CASE("Physics3D - a character walks up and down a slope, and no steeper one")
{
    MPhysics3DTest Test;
    Test.MakeGround();
    MCharacterTest::MakeBox(Test, FVector(600.0f, 0.0f, 0.0f), FVector(1000.0f, 400.0f, 20.0f), 30.0f);
    MCharacterTest::MakeBox(Test, FVector(600.0f, 1000.0f, 0.0f), FVector(1000.0f, 400.0f, 20.0f), 60.0f);

    MCharacterTest Gentle(Test, FVector(300.0f, 0.0f, 1.0f));
    Gentle.Walk({}, 2);
    Gentle.LeftGround = false;
    Gentle.Walk(FVector(400.0f, 0.0f, 0.0f), 90);
    CHECK(Gentle.GetFeet().X == doctest::Approx(900.0f).epsilon(0.02));
    CHECK(Gentle.GetFeet().Z > 150.0f);
    CHECK(Gentle.Moved.GroundNormal.Z == doctest::Approx(0.866f).epsilon(0.01));

    // Down again without a hop
    Gentle.Walk(FVector(-400.0f, 0.0f, 0.0f), 90);
    CHECK(Gentle.GetFeet().X == doctest::Approx(300.0f).epsilon(0.05));
    CHECK_FALSE(Gentle.LeftGround);

    MCharacterTest Steep(Test, FVector(300.0f, 1000.0f, 1.0f));
    Steep.Walk(FVector(400.0f, 0.0f, 0.0f), 90);
    CHECK(Steep.GetFeet().Z < 20.0f);
    CHECK(Steep.GetFeet().X < 620.0f);
}

TEST_CASE("Physics3D - a character slides off a slope too steep to stand on")
{
    MPhysics3DTest Test;
    Test.MakeGround();
    MCharacterTest::MakeBox(Test, FVector(0.0f, 0.0f, 0.0f), FVector(1000.0f, 400.0f, 20.0f), 60.0f);
    MCharacterTest Walker(Test, FVector(100.0f, 0.0f, 250.0f));
    Walker.Walk({}, 120);
    CHECK(Walker.GetFeet().Z < 30.0f);
}

TEST_CASE("Physics3D - a character that jumps up a slope lands on it")
{
    MPhysics3DTest Test;
    Test.MakeGround();
    MCharacterTest::MakeBox(Test, FVector(600.0f, 0.0f, 0.0f), FVector(1000.0f, 400.0f, 20.0f), 30.0f);
    MCharacterTest Walker(Test, FVector(350.0f, 0.0f, 1.0f));
    Walker.Walk(FVector(400.0f, 0.0f, 0.0f), 50);
    REQUIRE(Walker.Move.bOnGround);
    REQUIRE(Walker.GetFeet().Z > 20.0f);

    // It climbs 231 cm/s as it walks, so a jump of 400 meets the slope again before its top
    Walker.Jump(FVector(400.0f, 0.0f, 0.0f), 400.0f);
    CHECK_FALSE(Walker.Move.bOnGround);
    Walker.Walk(FVector(400.0f, 0.0f, 0.0f), 24);
    CHECK(Walker.Move.bOnGround);
    CHECK(Walker.Move.Velocity.Z == 0.0f);
}

TEST_CASE("Physics3D - a jump against a slope too steep gains no height from it")
{
    MPhysics3DTest Test;
    Test.MakeGround();
    MCharacterTest::MakeBox(Test, FVector(600.0f, 0.0f, 0.0f), FVector(1000.0f, 400.0f, 20.0f), 60.0f);
    MCharacterTest Walker(Test, FVector(480.0f, 0.0f, 1.0f));
    Walker.Walk(FVector(400.0f, 0.0f, 0.0f), 20);
    REQUIRE(Walker.Move.bOnGround);
    const float Start = Walker.GetFeet().Z;
    Walker.Jump(FVector(400.0f, 0.0f, 0.0f), 400.0f);
    float Highest = 0.0f;
    for (int32 Step = 0; Step < 120; ++Step)
    {
        Walker.Walk(FVector(400.0f, 0.0f, 0.0f), 1);
        Highest = LMathLibrary::Max(Highest, Walker.GetFeet().Z - Start);
    }

    // 400 up reaches 82 cm anywhere
    CHECK(Highest < 83.0f);
    CHECK(Walker.GetFeet().Z - Start < 5.0f);
}

TEST_CASE("Physics3D - a character that falls straight onto a slope stays where it lands")
{
    MPhysics3DTest Test;
    Test.MakeGround();
    MCharacterTest::MakeBox(Test, FVector(0.0f, 0.0f, 0.0f), FVector(2000.0f, 400.0f, 20.0f), 30.0f);

    // From several heights, so that the steps end at different distances above the slope
    for (const float Height : {200.0f, 203.0f, 207.0f, 211.0f})
    {
        CAPTURE(Height);
        MCharacterTest Walker(Test, FVector(0.0f, 0.0f, Height));
        Walker.Walk({}, 90);
        CHECK(Walker.Move.bOnGround);
        CHECK(Walker.Move.Velocity.Length() < 1.0f);
        CHECK(LMathLibrary::Abs(Walker.GetFeet().X) < 1.0f);
    }
}

TEST_CASE("Physics3D - a character with low steps stands on the ground, and walks up no taller edge")
{
    MPhysics3DTest Test;
    Test.MakeGround();
    MCharacterTest::MakeBox(Test, FVector(300.0f, 0.0f, 4.5f), FVector(400.0f, 400.0f, 9.0f));
    for (const float StepHeight : {0.0f, 5.0f, 12.0f})
    {
        CAPTURE(StepHeight);
        MCharacterTest Walker(Test, FVector(0.0f, 0.0f, 5.0f));
        Walker.Move.StepHeight = StepHeight;
        Walker.Walk({}, 20);
        REQUIRE(Walker.Move.bOnGround);
        CHECK(Walker.GetFeet().Z == doctest::Approx(0.0f).epsilon(0.005).scale(100.0));
        Walker.Walk(FVector(200.0f, 0.0f, 0.0f), 75);
        CHECK(Walker.GetFeet().Z == doctest::Approx(StepHeight < 9.0f ? 0.0f : 9.0f).epsilon(0.005).scale(100.0));
        CHECK((Walker.GetFeet().X > 200.0f) == (StepHeight > 9.0f));
    }
}

TEST_CASE("Physics3D - the ground of a character on an edge faces as its top does")
{
    MPhysics3DTest Test;
    Test.MakeGround();
    const FEntity Box = MCharacterTest::MakeBox(Test, FVector(0.0f, 0.0f, 100.0f), FVector(400.0f, 400.0f, 200.0f));
    MCharacterTest Walker(Test, FVector(220.0f, 0.0f, 205.0f));
    Walker.Walk({}, 1);
    for (int32 Step = 0; Step < 30 && !Walker.Move.bOnGround; ++Step)
    {
        Walker.Walk({}, 1);
    }
    CHECK(Walker.Moved.Ground == Box);
    CHECK(Walker.Moved.GroundNormal.Z == doctest::Approx(1.0f));
}

TEST_CASE("Physics3D - a character walks off a ledge and falls, and a ceiling stops its jump")
{
    MPhysics3DTest Test;
    Test.MakeGround();
    MCharacterTest::MakeBox(Test, FVector(0.0f, 0.0f, 100.0f), FVector(400.0f, 400.0f, 200.0f));
    MCharacterTest::MakeBox(Test, FVector(0.0f, 0.0f, 450.0f), FVector(400.0f, 400.0f, 100.0f));
    MCharacterTest Walker(Test, FVector(0.0f, 0.0f, 201.0f));
    Walker.Walk({}, 5);
    REQUIRE(Walker.Move.bOnGround);

    // 400 up reaches 82 cm, and there are 20 over its head
    Walker.Move.bOnGround = false;
    Walker.Move.Velocity.Z = 400.0f;
    float Highest = 0.0f;
    for (int32 Step = 0; Step < 60; ++Step)
    {
        Walker.Walk({}, 1);
        Highest = LMathLibrary::Max(Highest, Walker.GetFeet().Z);
    }
    CHECK(Highest == doctest::Approx(220.0f).epsilon(0.02));
    CHECK(Walker.GetFeet().Z == doctest::Approx(200.0f).epsilon(0.01));

    Walker.Walk(FVector(300.0f, 0.0f, 0.0f), 120);
    CHECK(Walker.LeftGround);
    CHECK(Walker.GetFeet().Z == doctest::Approx(0.0f).epsilon(0.01).scale(100.0));
}

TEST_CASE("Physics3D - a character goes along with what carries it, until a wall")
{
    MPhysics3DTest Test;
    Test.MakeGround();
    MCharacterTest::MakeBox(Test, FVector(200.0f, 0.0f, 150.0f), FVector(100.0f, 400.0f, 300.0f));
    MCharacterTest Walker(Test, {});
    Walker.Walk({}, 2);
    Walker.Move.Carried = FVector(5.0f, 0.0f, 0.0f);
    Walker.Walk({}, 10);
    CHECK(Walker.GetFeet().X == doctest::Approx(50.0f).epsilon(0.01));
    CHECK(Walker.Move.Velocity.Length() < 1.0f);
    Walker.Walk({}, 60);
    CHECK(Walker.GetFeet().X == doctest::Approx(115.0f).epsilon(0.01));
}

TEST_CASE("Physics3D - a character ignores its own collider, sensors and layers it leaves out")
{
    MPhysics3DTest Test;
    Test.MakeGround();
    const FEntity Own = Test.Make("Own", FVector(0.0f, 0.0f, 90.0f));
    Own.AddComponent<CBody3DComponent>().Type = EBody3DType::Kinematic;
    Own.AddComponent<CCollider3DComponent>().Shape = ECollider3DShape::Capsule;
    MCharacterTest::MakeBox(Test, FVector(200.0f, 0.0f, 100.0f), FVector(50.0f, 400.0f, 200.0f))
        .EditComponent<CCollider3DComponent>()
        .bSensor = true;
    MCharacterTest::MakeBox(Test, FVector(400.0f, 0.0f, 100.0f), FVector(50.0f, 400.0f, 200.0f))
        .EditComponent<CCollider3DComponent>()
        .Layer = "Ghost";
    MCharacterTest Walker(Test, {});
    Walker.Move.Character = Own;
    Walker.Move.Layers = SPhysics3DSubsystem::AllLayers & ~Test.Physics.GetLayerMask("Ghost");
    Walker.Walk(FVector(600.0f, 0.0f, 0.0f), 60);
    CHECK(Walker.GetFeet().X == doctest::Approx(600.0f).epsilon(0.01));
}

TEST_CASE("Physics3D - an impulse changes a body's velocity by itself over the mass")
{
    MPhysics3DTest Test;
    const FEntity Crate = Test.Make("Crate", {});
    Crate.AddComponent<CBody3DComponent>().Velocity = FVector(0.0f, 50.0f, 0.0f);
    Crate.AddComponent<CCollider3DComponent>().Shape = ECollider3DShape::Box;

    // Before the body exists and with a velocity set in the component: neither is lost
    Test.Physics.AddImpulse(Crate, FVector(100000.0f, 0.0f, 0.0f));
    Test.Step();
    REQUIRE(Test.Physics.GetMass(Crate) == doctest::Approx(1000.0f));
    const FVector Velocity = Crate.GetComponent<CBody3DComponent>().Velocity;
    CHECK(Velocity.X == doctest::Approx(100.0f));
    CHECK(Velocity.Y == doctest::Approx(50.0f));
    Test.Step(10);
    CHECK(Crate.GetComponent<CBody3DComponent>().Velocity.X == doctest::Approx(100.0f));

    // To the side of the middle it turns too, from right toward back
    Test.Physics.AddImpulseAt(Crate, FVector(100000.0f, 0.0f, 0.0f), MPhysics3DTest::GetLocation(Crate) + FVector(0.0f, 50.0f, 0.0f));
    Test.Step();
    CHECK(Crate.GetComponent<CBody3DComponent>().AngularVelocity.Z < -10.0f);
}

TEST_CASE("Physics3D - a force pushes a sleeping body for as long as it is given")
{
    MPhysics3DTest Test;
    const FEntity Crate = Test.Make("Crate", {});
    Crate.AddComponent<CBody3DComponent>();
    Crate.AddComponent<CCollider3DComponent>().Shape = ECollider3DShape::Box;
    Test.Step(120);
    for (int32 Step = 0; Step < 60; ++Step)
    {
        Test.Physics.AddForce(Crate, FVector(0.0f, 0.0f, 200000.0f));
        Test.Step();
    }

    // 200 cm/s2 on 1000 kg for a second
    CHECK(Crate.GetComponent<CBody3DComponent>().Velocity.Z == doctest::Approx(200.0f).epsilon(0.01));
    Test.Step(30);
    CHECK(Crate.GetComponent<CBody3DComponent>().Velocity.Z == doctest::Approx(200.0f).epsilon(0.01));

    // Forward at the right edge: it goes forward and turns from right toward back
    for (int32 Step = 0; Step < 10; ++Step)
    {
        Test.Physics.AddForceAt(
            Crate, FVector(120000.0f, 0.0f, 0.0f), MPhysics3DTest::GetLocation(Crate) + FVector(0.0f, 50.0f, 0.0f));
        Test.Step();
    }
    CHECK(Crate.GetComponent<CBody3DComponent>().Velocity.X == doctest::Approx(20.0f).epsilon(0.02));
    CHECK(Crate.GetComponent<CBody3DComponent>().AngularVelocity.Z < -5.0f);
}

TEST_CASE("Physics3D - a push waits where it was given when the world's origin moves")
{
    MPhysics3DTest Test;
    const FEntity Crate = Test.Make("Crate", FVector(1000.0f, 0.0f, 0.0f));
    Crate.AddComponent<CBody3DComponent>();
    Crate.AddComponent<CCollider3DComponent>().Shape = ECollider3DShape::Box;
    Test.Step();
    Test.Physics.AddImpulseAt(Crate, FVector(0.0f, 100000.0f, 0.0f), MPhysics3DTest::GetLocation(Crate));
    Test.World->ShiftOrigin(FVector(1000.0f, 0.0f, 0.0f));
    Test.Step();
    CHECK(Crate.GetComponent<CBody3DComponent>().Velocity.Y == doctest::Approx(100.0f));
    CHECK(Crate.GetComponent<CBody3DComponent>().AngularVelocity.Length() < 0.1f);
}

TEST_CASE("Physics3D - a ceiling that comes down on a standing character does not press it through the ground")
{
    MPhysics3DTest Test;
    Test.MakeGround();
    const FEntity Ceiling = MCharacterTest::MakeBox(Test, FVector(0.0f, 0.0f, 200.0f), FVector(400.0f, 400.0f, 20.0f));
    Ceiling.AddComponent<CBody3DComponent>().Type = EBody3DType::Kinematic;
    MCharacterTest Walker(Test, {});
    Walker.Walk({}, 2);
    for (int32 Index = 0; Index < 120; ++Index)
    {
        Ceiling.EditComponent<CTransformComponent>().Local.Location.Z -= 1.0f;
        Test.Step();
        Walker.Walk({}, 1);
        REQUIRE(Walker.Move.bOnGround);
        REQUIRE(Walker.GetFeet().Z > -2.0f);
    }
}
