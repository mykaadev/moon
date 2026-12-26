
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
