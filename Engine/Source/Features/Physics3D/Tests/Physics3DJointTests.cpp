
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Components/CJoint3DComponent.h"
#include "World/Components/CTransformComponent.h"
#include "Physics3D/Components/CWheel3DComponent.h"
#include "MPhysics3DTest.h"

TEST_CASE("Wheels on a rover's body spin with their motor and drive it forward, and steering turns it right")
{
    const auto Drive = [](bool bSteer)
    {
        const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
        Test.MakeGround();
        const FEntity Rover = Test.Make("Rover", FVector(0.0f, 0.0f, 60.0f));
        Rover.AddComponent<CBody3DComponent>();
        CCollider3DComponent Chassis = MPhysics3DTest::MakeBoxCollider(FVector(200.0f, 120.0f, 30.0f));
        Chassis.Density = 200.0f;
        Rover.AddComponent(Chassis);
        CCollider3DComponent Tire;
        Tire.Radius = 30.0f;
        Tire.Density = 500.0f;
        Tire.Friction = 1.0f;
        CWheel3DComponent Driven;
        Driven.MotorSpeed = 360.0f;
        Driven.MaxMotorTorque = 100.0f;
        TArray<FEntity> Wheels;
        for (const FVector Place : {FVector(70.0f, 80.0f, -25.0f), FVector(70.0f, -80.0f, -25.0f),
                 FVector(-70.0f, 80.0f, -25.0f), FVector(-70.0f, -80.0f, -25.0f)})
        {
            const FEntity Wheel = Test.Make("Wheel", Place);
            CHECK(Wheel.SetParent(Rover));
            Wheel.AddComponent<CBody3DComponent>();
            Wheel.AddComponent(Tire);
            Driven.bSteering = Place.X > 0.0f;
            Driven.SteeringAngle = bSteer && Driven.bSteering ? 20.0f : 0.0f;
            Wheel.AddComponent(Driven);
            Wheels.Add(Wheel);
        }
        Test.Step(180);
        struct FResult
        {
            FVector Location;
            FVector Facing;
            float Spin = 0.0f;
            FVector WheelOffset;
        };
        const FTransform Body = Rover.ComputeWorldTransform();
        FResult Result;
        Result.Location = Body.Location;
        Result.Facing = Body.Rotation.RotateVector(FVector::Forward());
        Result.Spin = Test.Physics.GetWheelSpinSpeed(Wheels[2]);
        Result.WheelOffset = Wheels[2].GetComponent<CTransformComponent>().Local.Location;
        return Result;
    };

    // Straight on: 360 degrees a second on wheels of 30 cm radius is about 188 cm/s
    const auto Straight = Drive(false);
    CHECK(Straight.Spin == doctest::Approx(360.0f).epsilon(0.05));
    CHECK(Straight.Location.X > 250.0f);
    CHECK(LMathLibrary::Abs(Straight.Location.Y) < 10.0f);
    CHECK(Straight.Location.Z > 30.0f);
    CHECK(Straight.Facing.X > 0.99f);

    // The wheel stays where it was put on the rover, within its suspension's travel
    CHECK(Straight.WheelOffset.X == doctest::Approx(-70.0f).epsilon(0.02));
    CHECK(LMathLibrary::Abs(Straight.WheelOffset.Z + 25.0f) <= 21.0f);

    const auto Turning = Drive(true);
    CHECK(Turning.Facing.Y > 0.2f);
    CHECK(Turning.Location.Y > 20.0f);
}

TEST_CASE("A hinge to the world swings about its axis and keeps its pivot; limits stop it, and a motor turns it")
{
    // An arm 100 cm long, out along forward from its pivot, hinged about the right axis
    const auto MakeArm = [](const MPhysics3DTest& Test, const CJoint3DComponent& Joint)
    {
        const FEntity Arm = Test.Make("Arm", FVector(0.0f, 0.0f, 300.0f));
        Arm.AddComponent<CBody3DComponent>();
        CCollider3DComponent Ahead = MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 10.0f, 10.0f));
        Ahead.Offset = FVector(50.0f, 0.0f, 0.0f);
        Arm.AddComponent(Ahead);
        Arm.AddComponent(Joint);
        return Arm;
    };

    // Free: it swings down, and its pivot stays where it was
    {
        const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
        CJoint3DComponent Free;
        Free.Axis = FVector::Right();
        const FEntity Arm = MakeArm(Test, Free);
        Test.Step(30);
        const FTransform Placed = Arm.ComputeWorldTransform();
        CHECK((Placed.Location - FVector(0.0f, 0.0f, 300.0f)).Length() < 1.0f);
        CHECK(Placed.Rotation.RotateVector(FVector::Forward()).Z < -0.5f);
    }

    // Limited to 30 degrees down, it stops there
    {
        const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
        CJoint3DComponent Limited;
        Limited.Axis = FVector::Right();
        Limited.bLimited = true;
        Limited.LowerAngle = -30.0f;
        Limited.UpperAngle = 30.0f;
        const FEntity Arm = MakeArm(Test, Limited);
        Test.Step(120);
        const float Down = LMathLibrary::RadiansToDegrees(
            LMathLibrary::Asin(-Arm.ComputeWorldTransform().Rotation.RotateVector(FVector::Forward()).Z));
        CHECK(Down == doctest::Approx(30.0f).epsilon(0.08));
    }

    // Without gravity, a motor of 90 degrees a second about up turns forward toward right in a second
    {
        const MPhysics3DTest Test;
        CJoint3DComponent Driven;
        Driven.Axis = FVector::Up();
        Driven.MotorSpeed = 90.0f;
        Driven.MaxMotorTorque = 1000.0f;
        const FEntity Arm = MakeArm(Test, Driven);
        Test.Step(60);
        const FTransform Placed = Arm.ComputeWorldTransform();
        CHECK(Placed.Rotation.RotateVector(FVector::Forward()).Y > 0.98f);
        CHECK((Placed.Location - FVector(0.0f, 0.0f, 300.0f)).Length() < 1.0f);

        // A new speed turns it back, on the same joint
        Arm.EditComponent<CJoint3DComponent>().MotorSpeed = -90.0f;
        Test.Step(60);
        CHECK(Arm.ComputeWorldTransform().Rotation.RotateVector(FVector::Forward()).X > 0.98f);
    }
}

TEST_CASE("A fixed joint holds a body on its parent's body, or on another entity's, and lets go when it goes")
{
    // On the parent's moving body, the child keeps its place on the parent
    {
        const MPhysics3DTest Test;
        const FEntity Cart = Test.Make("Cart", {});
        Cart.AddComponent<CBody3DComponent>().Velocity = FVector(100.0f, 0.0f, 50.0f);
        Cart.AddComponent<CCollider3DComponent>().Shape = ECollider3DShape::Box;
        const FEntity Load = Test.Make("Load", FVector(0.0f, 0.0f, 100.0f));
        CHECK(Load.SetParent(Cart));
        Load.AddComponent<CBody3DComponent>().Velocity = FVector(100.0f, 0.0f, 50.0f);
        Load.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(50.0f, 50.0f, 50.0f)));
        Load.AddComponent<CJoint3DComponent>().Type = EJoint3DType::Fixed;
        Test.Step(60);
        CHECK(MPhysics3DTest::GetLocation(Cart).X > 90.0f);
        CHECK((Load.GetComponent<CTransformComponent>().Local.Location - FVector(0.0f, 0.0f, 100.0f)).Length() < 1.0f);
    }

    // On a post that Other names, under gravity: the sign hangs where it was put, until the post goes
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const FEntity Post = Test.Make("Post", FVector(0.0f, 0.0f, 200.0f));
    Post.SetId(FEntityId::New());
    Post.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(10.0f, 10.0f, 400.0f)));
    const FEntity Sign = Test.Make("Sign", FVector(30.0f, 0.0f, 300.0f));
    Sign.AddComponent<CBody3DComponent>();
    Sign.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(40.0f, 4.0f, 30.0f)));
    CJoint3DComponent Held;
    Held.Type = EJoint3DType::Fixed;
    Held.Other = FEntityRef::To(Post);
    Sign.AddComponent(Held);
    Test.Step(60);
    CHECK((MPhysics3DTest::GetLocation(Sign) - FVector(30.0f, 0.0f, 300.0f)).Length() < 1.0f);

    // The post set higher takes the sign along, though it sleeps
    REQUIRE(Test.IsAsleep(Sign));
    Post.EditComponent<CTransformComponent>().Local.Location.Z = 300.0f;
    Test.Step(60);
    CHECK((MPhysics3DTest::GetLocation(Sign) - FVector(30.0f, 0.0f, 400.0f)).Length() < 1.0f);
    Post.Destroy();
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Sign).Z < 350.0f);
}

TEST_CASE("What a joint holds at rest falls when the entity it hangs on is switched off, with a body or without")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const FEntity Post = Test.Make("Post", FVector(0.0f, 0.0f, 200.0f));
    const FEntity Lift = Test.Make("Lift", FVector(0.0f, 1000.0f, 200.0f));
    Lift.AddComponent<CBody3DComponent>().Type = EBody3DType::Kinematic;
    TArray<FEntity> Signs;
    for (const FEntity Holder : {Post, Lift})
    {
        // The sign touches nothing: only its joint holds it
        Holder.SetId(FEntityId::New());
        Holder.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(10.0f, 10.0f, 400.0f)));
        const FEntity Sign = Test.Make("Sign", MPhysics3DTest::GetLocation(Holder) + FVector(60.0f, 0.0f, 100.0f));
        Sign.AddComponent<CBody3DComponent>();
        Sign.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(40.0f, 4.0f, 30.0f)));
        CJoint3DComponent Held;
        Held.Type = EJoint3DType::Fixed;
        Held.Other = FEntityRef::To(Holder);
        Sign.AddComponent(Held);
        Signs.Add(Sign);
    }
    Test.Step(120);
    REQUIRE(Test.IsAsleep(Signs[0]));
    REQUIRE(Test.IsAsleep(Signs[1]));

    // Half a second of free fall is 122.5 cm
    Post.SetActive(false);
    Lift.SetActive(false);
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Signs[0]).Z == doctest::Approx(300.0f - 122.5f).epsilon(0.02));
    CHECK(MPhysics3DTest::GetLocation(Signs[1]).Z == doctest::Approx(300.0f - 122.5f).epsilon(0.02));
}
