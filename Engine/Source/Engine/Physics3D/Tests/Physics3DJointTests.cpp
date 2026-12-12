#include "MPhysics3DTest.h"

TEST_CASE("Wheels on a rover's body spin with their motor and drive it forward, and steering turns it right")
{
    const auto Drive = [](bool bSteer)
    {
        const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
        Test.MakeGround();
        const MEntity Rover = Test.Make("Rover", {0.0f, 0.0f, 60.0f});
        Rover.AddComponent<FBody3DComponent>();
        Rover.AddComponent<FCollider3DComponent>(
            {.Shape = ECollider3DShape::Box, .Size = {200.0f, 120.0f, 30.0f}, .Density = 200.0f});
        TArray<MEntity> Wheels;
        for (const FVector Place : {FVector{70.0f, 80.0f, -25.0f}, FVector{70.0f, -80.0f, -25.0f},
                 FVector{-70.0f, 80.0f, -25.0f}, FVector{-70.0f, -80.0f, -25.0f}})
        {
            const MEntity Wheel = Test.Make("Wheel", Place);
            CHECK(Wheel.SetParent(Rover));
            Wheel.AddComponent<FBody3DComponent>();
            Wheel.AddComponent<FCollider3DComponent>({.Radius = 30.0f, .Density = 500.0f, .Friction = 1.0f});
            const bool bFront = Place.X > 0.0f;
            Wheel.AddComponent<FWheel3DComponent>({.MotorSpeed = 360.0f,
                .MaxMotorTorque = 100.0f,
                .bSteering = bFront,
                .SteeringAngle = bSteer && bFront ? 20.0f : 0.0f});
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
        return FResult{.Location = Body.Location,
            .Facing = Body.Rotation.RotateVector(FVector::Forward()),
            .Spin = Test.Physics.GetWheelSpinSpeed(Wheels[2]),
            .WheelOffset = Wheels[2].GetComponent<FTransformComponent>().Local.Location};
    };

    // Straight on: 360 degrees a second on wheels of 30 cm radius is about 188 cm/s
    const auto Straight = Drive(false);
    CHECK(Straight.Spin == doctest::Approx(360.0f).epsilon(0.05));
    CHECK(Straight.Location.X > 250.0f);
    CHECK(FMath::Abs(Straight.Location.Y) < 10.0f);
    CHECK(Straight.Location.Z > 30.0f);
    CHECK(Straight.Facing.X > 0.99f);

    // The wheel stays where it was put on the rover, within its suspension's travel
    CHECK(Straight.WheelOffset.X == doctest::Approx(-70.0f).epsilon(0.02));
    CHECK(FMath::Abs(Straight.WheelOffset.Z + 25.0f) <= 21.0f);

    const auto Turning = Drive(true);
    CHECK(Turning.Facing.Y > 0.2f);
    CHECK(Turning.Location.Y > 20.0f);
}

TEST_CASE("A wheel's motor torque changes every step without moving where the wheel hangs")
{
    // A rover whose motors push alternately harder and softer, as a brake or a throttle does
    const auto Drive = [](bool bChangeTorque)
    {
        const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
        Test.MakeGround();
        const MEntity Rover = Test.Make("Rover", {0.0f, 0.0f, 60.0f});
        Rover.AddComponent<FBody3DComponent>();
        Rover.AddComponent<FCollider3DComponent>(
            {.Shape = ECollider3DShape::Box, .Size = {200.0f, 120.0f, 30.0f}, .Density = 200.0f});
        TArray<MEntity> Wheels;
        for (const FVector Place : {FVector{70.0f, 80.0f, -25.0f}, FVector{70.0f, -80.0f, -25.0f},
                 FVector{-70.0f, 80.0f, -25.0f}, FVector{-70.0f, -80.0f, -25.0f}})
        {
            const MEntity Wheel = Test.Make("Wheel", Place);
            CHECK(Wheel.SetParent(Rover));
            Wheel.AddComponent<FBody3DComponent>();
            Wheel.AddComponent<FCollider3DComponent>({.Radius = 30.0f, .Density = 500.0f, .Friction = 1.0f});
            Wheel.AddComponent<FWheel3DComponent>({.MotorSpeed = 360.0f, .MaxMotorTorque = 100.0f});
            Wheels.Add(Wheel);
        }
        for (int32 Step = 0; Step < 180; ++Step)
        {
            for (const MEntity Wheel : Wheels)
            {
                Wheel.EditComponent<FWheel3DComponent>().MaxMotorTorque = bChangeTorque && Step % 2 == 1 ? 120.0f : 100.0f;
            }
            Test.Step();
        }
        return FVector2{MPhysics3DTest::GetLocation(Rover).Z, Wheels[2].GetComponent<FTransformComponent>().Local.Location.Z};
    };

    // The suspension holds the rover at the same height either way: the wheels stay where they were put
    const FVector2 Steady = Drive(false);
    const FVector2 Changing = Drive(true);
    CHECK(Changing.X == doctest::Approx(Steady.X).epsilon(0.02));
    CHECK(FMath::Abs(Changing.Y + 25.0f) <= 21.0f);
}

TEST_CASE("A hinge to the world swings about its axis and keeps its pivot; limits stop it, and a motor turns it")
{
    // An arm 100 cm long, out along forward from its pivot, hinged about the right axis
    const auto MakeArm = [](const MPhysics3DTest& Test, const FJoint3DComponent& Joint)
    {
        const MEntity Arm = Test.Make("Arm", {0.0f, 0.0f, 300.0f});
        Arm.AddComponent<FBody3DComponent>();
        Arm.AddComponent<FCollider3DComponent>(
            {.Shape = ECollider3DShape::Box, .Size = {100.0f, 10.0f, 10.0f}, .Offset = {50.0f, 0.0f, 0.0f}});
        Arm.AddComponent<FJoint3DComponent>(Joint);
        return Arm;
    };

    // Free: it swings down, and its pivot stays where it was
    {
        const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
        const MEntity Arm = MakeArm(Test, {.Axis = FVector::Right()});
        Test.Step(30);
        const FTransform Placed = Arm.ComputeWorldTransform();
        CHECK((Placed.Location - FVector{0.0f, 0.0f, 300.0f}).Length() < 1.0f);
        CHECK(Placed.Rotation.RotateVector(FVector::Forward()).Z < -0.5f);
    }

    // Limited to 30 degrees down, it stops there
    {
        const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
        const MEntity Arm =
            MakeArm(Test, {.Axis = FVector::Right(), .bLimited = true, .LowerAngle = -30.0f, .UpperAngle = 30.0f});
        Test.Step(120);
        const float Down = FMath::RadiansToDegrees(
            FMath::Asin(-Arm.ComputeWorldTransform().Rotation.RotateVector(FVector::Forward()).Z));
        CHECK(Down == doctest::Approx(30.0f).epsilon(0.08));
    }

    // Without gravity, a motor of 90 degrees a second about up turns forward toward right in a second
    {
        const MPhysics3DTest Test;
        const MEntity Arm = MakeArm(Test, {.Axis = FVector::Up(), .MotorSpeed = 90.0f, .MaxMotorTorque = 1000.0f});
        Test.Step(60);
        const FTransform Placed = Arm.ComputeWorldTransform();
        CHECK(Placed.Rotation.RotateVector(FVector::Forward()).Y > 0.98f);
        CHECK((Placed.Location - FVector{0.0f, 0.0f, 300.0f}).Length() < 1.0f);

        // A new speed turns it back, on the same joint
        Arm.EditComponent<FJoint3DComponent>().MotorSpeed = -90.0f;
        Test.Step(60);
        CHECK(Arm.ComputeWorldTransform().Rotation.RotateVector(FVector::Forward()).X > 0.98f);
    }
}

TEST_CASE("A hinge's axis and limits are in the entity's own frame, under a turned parent")
{
    // A static base turned a quarter about up; the arm on it points along the base's forward, hinged about the base's right
    const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const MEntity Base = Test.Make("Base", {0.0f, 0.0f, 300.0f});
    Base.EditComponent<FTransformComponent>().Local.Rotation =
        FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(90.0f));
    Base.AddComponent<FCollider3DComponent>({.Radius = 5.0f});
    const MEntity Arm = Test.Make("Arm", {});
    CHECK(Arm.SetParent(Base));
    Arm.AddComponent<FBody3DComponent>();
    Arm.AddComponent<FCollider3DComponent>(
        {.Shape = ECollider3DShape::Box, .Size = {100.0f, 10.0f, 10.0f}, .Offset = {50.0f, 0.0f, 0.0f}});
    Arm.AddComponent<FJoint3DComponent>({.Axis = FVector::Right(), .bLimited = true, .LowerAngle = -30.0f, .UpperAngle = 30.0f});
    Test.Step(120);

    // It stops 30 degrees down, still in the plane of the base's forward, with its pivot in place
    const FTransform Placed = Arm.ComputeWorldTransform();
    const FVector Ahead = Placed.Rotation.RotateVector(FVector::Forward());
    const FVector BaseAhead = Base.ComputeWorldTransform().Rotation.RotateVector(FVector::Forward());
    CHECK(FMath::RadiansToDegrees(FMath::Asin(-Ahead.Z)) == doctest::Approx(30.0f).epsilon(0.08));
    CHECK(FVector::DotProduct(FVector{Ahead.X, Ahead.Y, 0.0f}.GetSafeNormal(), BaseAhead) > 0.99f);
    CHECK((Placed.Location - FVector{0.0f, 0.0f, 300.0f}).Length() < 1.0f);
}

TEST_CASE("A fixed joint holds a body on its parent's body, or on another entity's, and lets go when it goes")
{
    // On the parent's moving body, the child keeps its place on the parent
    {
        const MPhysics3DTest Test;
        const MEntity Cart = Test.Make("Cart", {});
        Cart.AddComponent<FBody3DComponent>({.Velocity = {100.0f, 0.0f, 50.0f}});
        Cart.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Box});
        const MEntity Load = Test.Make("Load", {0.0f, 0.0f, 100.0f});
        CHECK(Load.SetParent(Cart));
        Load.AddComponent<FBody3DComponent>({.Velocity = {100.0f, 0.0f, 50.0f}});
        Load.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {50.0f, 50.0f, 50.0f}});
        Load.AddComponent<FJoint3DComponent>({.Type = EJoint3DType::Fixed});
        Test.Step(60);
        CHECK(MPhysics3DTest::GetLocation(Cart).X > 90.0f);
        CHECK((Load.GetComponent<FTransformComponent>().Local.Location - FVector{0.0f, 0.0f, 100.0f}).Length() < 1.0f);
    }

    // On a post that Other names, under gravity: the sign hangs where it was put, until the post goes
    const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const MEntity Post = Test.Make("Post", {0.0f, 0.0f, 200.0f});
    Post.SetId(FEntityId::New());
    Post.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {10.0f, 10.0f, 400.0f}});
    const MEntity Sign = Test.Make("Sign", {30.0f, 0.0f, 300.0f});
    Sign.AddComponent<FBody3DComponent>();
    Sign.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {40.0f, 4.0f, 30.0f}});
    Sign.AddComponent<FJoint3DComponent>({.Type = EJoint3DType::Fixed, .Other = FEntityRef::To(Post)});
    Test.Step(60);
    CHECK((MPhysics3DTest::GetLocation(Sign) - FVector{30.0f, 0.0f, 300.0f}).Length() < 1.0f);
    Post.Destroy();
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Sign).Z < 250.0f);
}

TEST_CASE("A joint whose other entity has no body yet waits, and holds once that entity gets one")
{
    const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const MEntity Post = Test.Make("Post", {0.0f, 0.0f, 200.0f});
    Post.SetId(FEntityId::New());
    const MEntity Sign = Test.Make("Sign", {30.0f, 0.0f, 300.0f});
    Sign.AddComponent<FBody3DComponent>();
    Sign.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {40.0f, 4.0f, 30.0f}});
    Sign.AddComponent<FJoint3DComponent>({.Type = EJoint3DType::Fixed, .Other = FEntityRef::To(Post)});
    Test.Step(10);
    CHECK(MPhysics3DTest::GetLocation(Sign).Z < 295.0f);

    // Given a body, the post holds the sign near where it was then, without the sign being touched
    Post.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {10.0f, 10.0f, 400.0f}});
    Test.Step(30);
    const FVector Held = MPhysics3DTest::GetLocation(Sign);
    Test.Step(30);
    CHECK(Held.Z > 250.0f);
    CHECK((MPhysics3DTest::GetLocation(Sign) - Held).Length() < 1.0f);
}

TEST_CASE("A joint follows its component: removed, the body falls; a new type makes it again; a parent's new body "
          "takes it over")
{
    const MPhysics3DTest Test({0.0f, 0.0f, -980.0f});
    const MEntity Holder = Test.Make("Holder", {0.0f, 0.0f, 500.0f});
    const MEntity Lamp = Test.Make("Lamp", {0.0f, 0.0f, -50.0f});
    CHECK(Lamp.SetParent(Holder));
    Lamp.AddComponent<FBody3DComponent>();
    Lamp.AddComponent<FCollider3DComponent>({.Radius = 10.0f});
    Lamp.AddComponent<FJoint3DComponent>({.Type = EJoint3DType::Fixed});
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Lamp).Z == doctest::Approx(450.0f).epsilon(0.002));

    // A parent with a body of its own: the joint holds on to it instead of the world, and both fall together
    Holder.AddComponent<FBody3DComponent>();
    Holder.AddComponent<FCollider3DComponent>({.Radius = 10.0f});
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Holder).Z < 480.0f);
    CHECK((Lamp.GetComponent<FTransformComponent>().Local.Location - FVector{0.0f, 0.0f, -50.0f}).Length() < 1.0f);

    // The holder made static again: a hinge about right lets the lamp swing, but not fall
    Holder.EditComponent<FBody3DComponent>().Type = EBody3DType::Static;
    Lamp.EditComponent<FJoint3DComponent>().Type = EJoint3DType::Hinge;
    Lamp.EditComponent<FJoint3DComponent>().Axis = FVector::Right();
    Lamp.EditComponent<FBody3DComponent>().Velocity = {100.0f, 0.0f, 0.0f};
    const FVector Pivot = MPhysics3DTest::GetLocation(Lamp);
    Test.Step(20);
    CHECK((MPhysics3DTest::GetLocation(Lamp) - Pivot).Length() < 1.0f);

    // Removed, the lamp falls
    Lamp.RemoveComponent<FJoint3DComponent>();
    Test.Step(30);
    CHECK(MPhysics3DTest::GetLocation(Lamp).Z < Pivot.Z - 50.0f);
}

TEST_CASE("Debug drawing shows a joint's line to its other body, and a hinge's axis with a ring")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    MDebugCategories Categories;
    Categories.RegisterPhysics();
    Debug.AddCategories(Categories);
    Debug.SetShown(MDebugCategories::Bodies, true);
    const MEntity Parent = World->CreateEntity("Parent");
    Parent.AddComponent<FTransformComponent>();
    const MEntity Door = World->CreateEntity("Door");
    Door.AddComponent<FTransformComponent>();
    CHECK(Door.SetParent(Parent));
    Door.AddComponent<FBody3DComponent>();
    World->RefreshTransforms();
    TArray<FDebugShape> Shapes;
    FPhysics3DDebug::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.IsEmpty());

    Door.AddComponent<FJoint3DComponent>({.Type = EJoint3DType::Fixed});
    FPhysics3DDebug::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.Num() == 1);

    Door.EditComponent<FJoint3DComponent>().Type = EJoint3DType::Hinge;
    Shapes.Clear();
    FPhysics3DDebug::AddColliderShapes(Debug, *World, 1.0f, Shapes);
    CHECK(Shapes.Num() == 2 + 24);
}
