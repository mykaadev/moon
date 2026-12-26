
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

TEST_CASE("A wheel's motor torque changes every step without moving where the wheel hangs")
{
    // A rover whose motors push alternately harder and softer, as a brake or a throttle does
    const auto Drive = [](bool bChangeTorque)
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
            Wheel.AddComponent(Driven);
            Wheels.Add(Wheel);
        }
        for (int32 Step = 0; Step < 180; ++Step)
        {
            for (const FEntity Wheel : Wheels)
            {
                Wheel.EditComponent<CWheel3DComponent>().MaxMotorTorque = bChangeTorque && Step % 2 == 1 ? 120.0f : 100.0f;
            }
            Test.Step();
        }
        return FVector2(MPhysics3DTest::GetLocation(Rover).Z, Wheels[2].GetComponent<CTransformComponent>().Local.Location.Z);
    };

    // The suspension holds the rover at the same height either way
    const FVector2 Steady = Drive(false);
    const FVector2 Changing = Drive(true);
    CHECK(Changing.X == doctest::Approx(Steady.X).epsilon(0.02));
    CHECK(LMathLibrary::Abs(Changing.Y + 25.0f) <= 21.0f);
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

TEST_CASE("A hinge's limits that change while it is open still count from where it was placed")
{
    // A door on a hinge about up, without gravity, which its motor opens to 30 degrees in 20 steps
    const MPhysics3DTest Test;
    const FEntity Door = Test.Make("Door", FVector(0.0f, 0.0f, 100.0f));
    Door.AddComponent<CBody3DComponent>();
    CCollider3DComponent Leaf = MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 10.0f, 200.0f));
    Leaf.Offset = FVector(50.0f, 0.0f, 0.0f);
    Leaf.Density = 100.0f;
    Door.AddComponent(Leaf);
    CJoint3DComponent Hinge;
    Hinge.bLimited = true;
    Hinge.LowerAngle = 0.0f;
    Hinge.UpperAngle = 45.0f;
    Hinge.MotorSpeed = 90.0f;
    Hinge.MaxMotorTorque = 1000.0f;
    Door.AddComponent(Hinge);
    const auto GetAngle = [Door]()
    {
        const FVector Ahead = Door.ComputeWorldTransform().Rotation.RotateVector(FVector::Forward());
        return LMathLibrary::RadiansToDegrees(LMathLibrary::Atan2(Ahead.Y, Ahead.X));
    };
    Test.Step(20);
    REQUIRE(GetAngle() == doctest::Approx(30.0f).epsilon(0.05));

    // It opens on to the new limit, and closes to where it was placed
    Door.EditComponent<CJoint3DComponent>().UpperAngle = 90.0f;
    Test.Step(120);
    CHECK(GetAngle() == doctest::Approx(90.0f).epsilon(0.02));
    Door.EditComponent<CJoint3DComponent>().MotorSpeed = -90.0f;
    Test.Step(120);
    CHECK(LMathLibrary::Abs(GetAngle()) < 1.0f);
}

TEST_CASE("A steered wheel whose springs or largest angle change still steers from straight ahead")
{
    // A wheel on a floating rover: its axle on the rover says how far it steers
    const MPhysics3DTest Test;
    const FEntity Rover = Test.Make("Rover", {});
    Rover.AddComponent<CBody3DComponent>();
    Rover.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(200.0f, 120.0f, 30.0f)));
    const FEntity Wheel = Test.Make("Wheel", FVector(70.0f, 100.0f, 0.0f));
    REQUIRE(Wheel.SetParent(Rover));
    Wheel.AddComponent<CBody3DComponent>();
    Wheel.AddComponent<CCollider3DComponent>().Radius = 30.0f;
    CWheel3DComponent Steered;
    Steered.bSteering = true;
    Steered.SteeringAngle = 30.0f;
    Steered.MaxSteeringAngle = 20.0f;
    Wheel.AddComponent(Steered);
    const auto GetSteering = [Wheel]()
    {
        const FVector Axle = Wheel.GetComponent<CTransformComponent>().Local.Rotation.RotateVector(FVector::Right());
        return LMathLibrary::RadiansToDegrees(LMathLibrary::Atan2(-Axle.X, Axle.Y));
    };
    Test.Step(120);
    REQUIRE(GetSteering() == doctest::Approx(20.0f).epsilon(0.02));

    // A larger angle lets it turn on to the 30 degrees it is asked for
    Wheel.EditComponent<CWheel3DComponent>().MaxSteeringAngle = 45.0f;
    Test.Step(120);
    CHECK(GetSteering() == doctest::Approx(30.0f).epsilon(0.02));

    // A stiffer suspension leaves straight ahead where it is
    Wheel.EditComponent<CWheel3DComponent>().SuspensionFrequency = 8.0f;
    Wheel.EditComponent<CWheel3DComponent>().SteeringAngle = 0.0f;
    Test.Step(120);
    CHECK(LMathLibrary::Abs(GetSteering()) < 0.5f);
}

TEST_CASE("A hinge's axis and limits are in the entity's own frame, under a turned parent")
{
    // A static base turned a quarter about up, with an arm hinged about the base's right
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const FEntity Base = Test.Make("Base", FVector(0.0f, 0.0f, 300.0f));
    Base.EditComponent<CTransformComponent>().Local.Rotation =
        FQuat::FromAxisAngle(FVector::Up(), LMathLibrary::DegreesToRadians(90.0f));
    Base.AddComponent<CCollider3DComponent>().Radius = 5.0f;
    const FEntity Arm = Test.Make("Arm", {});
    CHECK(Arm.SetParent(Base));
    Arm.AddComponent<CBody3DComponent>();
    CCollider3DComponent OutAhead = MPhysics3DTest::MakeBoxCollider(FVector(100.0f, 10.0f, 10.0f));
    OutAhead.Offset = FVector(50.0f, 0.0f, 0.0f);
    Arm.AddComponent(OutAhead);
    CJoint3DComponent Limited;
    Limited.Axis = FVector::Right();
    Limited.bLimited = true;
    Limited.LowerAngle = -30.0f;
    Limited.UpperAngle = 30.0f;
    Arm.AddComponent(Limited);
    Test.Step(120);

    // It stops 30 degrees down, still in the plane of the base's forward, with its pivot in place
    const FTransform Placed = Arm.ComputeWorldTransform();
    const FVector Ahead = Placed.Rotation.RotateVector(FVector::Forward());
    const FVector BaseAhead = Base.ComputeWorldTransform().Rotation.RotateVector(FVector::Forward());
    CHECK(LMathLibrary::RadiansToDegrees(LMathLibrary::Asin(-Ahead.Z)) == doctest::Approx(30.0f).epsilon(0.08));
    CHECK(FVector::DotProduct(FVector(Ahead.X, Ahead.Y, 0.0f).GetSafeNormal(), BaseAhead) > 0.99f);
    CHECK((Placed.Location - FVector(0.0f, 0.0f, 300.0f)).Length() < 1.0f);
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

TEST_CASE("A joint whose other entity has no body yet waits, and holds once that entity gets one")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const FEntity Post = Test.Make("Post", FVector(0.0f, 0.0f, 200.0f));
    Post.SetId(FEntityId::New());
    const FEntity Sign = Test.Make("Sign", FVector(30.0f, 0.0f, 300.0f));
    Sign.AddComponent<CBody3DComponent>();
    Sign.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(40.0f, 4.0f, 30.0f)));
    CJoint3DComponent Held;
    Held.Type = EJoint3DType::Fixed;
    Held.Other = FEntityRef::To(Post);
    Sign.AddComponent(Held);
    Test.Step(10);
    CHECK(MPhysics3DTest::GetLocation(Sign).Z < 295.0f);

    // Given a body, the post holds the sign near where it was then, without the sign being touched
    Post.AddComponent(MPhysics3DTest::MakeBoxCollider(FVector(10.0f, 10.0f, 400.0f)));
    Test.Step(30);
    const FVector HeldAt = MPhysics3DTest::GetLocation(Sign);
    Test.Step(30);
    CHECK(HeldAt.Z > 250.0f);
    CHECK((MPhysics3DTest::GetLocation(Sign) - HeldAt).Length() < 1.0f);
}

TEST_CASE("A joint follows its component: removed, the body falls; a new type makes it again; a parent's new body "
          "takes it over")
{
    const MPhysics3DTest Test(FVector(0.0f, 0.0f, -980.0f));
    const FEntity Holder = Test.Make("Holder", FVector(0.0f, 0.0f, 500.0f));
    const FEntity Lamp = Test.Make("Lamp", FVector(0.0f, 0.0f, -50.0f));
    CHECK(Lamp.SetParent(Holder));
    Lamp.AddComponent<CBody3DComponent>();
    Lamp.AddComponent<CCollider3DComponent>().Radius = 10.0f;
    Lamp.AddComponent<CJoint3DComponent>().Type = EJoint3DType::Fixed;
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Lamp).Z == doctest::Approx(450.0f).epsilon(0.002));

    // A parent with its own body: the joint holds it, and both fall together
    Holder.AddComponent<CBody3DComponent>();
    Holder.AddComponent<CCollider3DComponent>().Radius = 10.0f;
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Holder).Z < 480.0f);
    CHECK((Lamp.GetComponent<CTransformComponent>().Local.Location - FVector(0.0f, 0.0f, -50.0f)).Length() < 1.0f);

    // The holder made static again: a hinge about right lets the lamp swing, but not fall
    Holder.EditComponent<CBody3DComponent>().Type = EBody3DType::Static;
    Lamp.EditComponent<CJoint3DComponent>().Type = EJoint3DType::Hinge;
    Lamp.EditComponent<CJoint3DComponent>().Axis = FVector::Right();
    Lamp.EditComponent<CBody3DComponent>().Velocity = FVector(100.0f, 0.0f, 0.0f);
    const FVector Pivot = MPhysics3DTest::GetLocation(Lamp);
    Test.Step(20);
    CHECK((MPhysics3DTest::GetLocation(Lamp) - Pivot).Length() < 1.0f);

    // Removed, the lamp falls
    Lamp.RemoveComponent<CJoint3DComponent>();
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Lamp).Z < Pivot.Z - 50.0f);
}

TEST_CASE("Debug drawing shows a joint's line to its other body, and a hinge's axis with a ring")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    SDebugDrawSubsystem& Debug = World->AddSubsystem<SDebugDrawSubsystem>(ETickGroup::PrePhysics);
    MDebugCategoryRegistry Categories;
    Categories.RegisterPhysics();
    Debug.AddCategories(Categories);
    Debug.SetShown(MDebugCategoryRegistry::Bodies, true);
    const FEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<CTransformComponent>();
    const FEntity Door = World->CreateEntity("Door");
    Door.AddComponent<CTransformComponent>();
    CHECK(Door.SetParent(Parent));
    Door.AddComponent<CBody3DComponent>();
    World->RefreshTransforms();
    TArray<FDebugShape> Shapes;
    LPhysics3DDebugLibrary::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.IsEmpty());

    Door.AddComponent<CJoint3DComponent>().Type = EJoint3DType::Fixed;
    LPhysics3DDebugLibrary::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.Num() == 1);

    Door.EditComponent<CJoint3DComponent>().Type = EJoint3DType::Hinge;
    Shapes.Clear();
    LPhysics3DDebugLibrary::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.Num() == 2 + 24);
}
