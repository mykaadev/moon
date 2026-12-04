#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Delivery/Components/FCargoComponent.h"
#include "Delivery/MCargoDelivery.h"
#include "FOutpostTypes.h"
#include "FileSystem/Library/FPath.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Physics3D/MPhysics3D.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rover/MRoverAutopilot.h"
#include "Rover/MRoverController.h"
#include "Setup/Library/FOutpostSetup.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// The expected numbers come from the tuning table in Docs/GameDesign.md

// A flat, empty world of the Moon's gravity, with the project's prefabs and the delivery job,
// which the test steps as the application steps the game's
class FOutpostTest final
{
public: // Functions
    /** The world, its ground and the game's settings */
    FOutpostTest()
    {
        MPhysics3D::RegisterComponents(Types);
        FOutpostTypes::Register(Types);
        const FString Content = FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../../Content");
        TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Content);
        REQUIRE(Created.IsOk());
        Assets = Created.StealValue();
        Prefabs = MakeUnique<MPrefabLibrary>(*Assets, Types);
        TResult<FOutpostGameComponent> Found = FOutpostSetup::FindSettings(*Assets, *Prefabs);
        REQUIRE(Found.IsOk());
        Settings = Found.StealValue();

        World = MWorld::Create();
        World->AddSubsystem<MPhysics3D>(ETickGroup::Physics);
        Delivery = &World->AddSubsystem<MCargoDelivery>(ETickGroup::PostPhysics);
        REQUIRE(FOutpostSetup::AddGravity(*World, Settings.Gravity));

        // A slab of ground 400 m across, its top at zero
        MEntity Ground = World->CreateEntity("Ground");
        Ground.Add<FTransformComponent>().Local.Location = {0.0f, 0.0f, -50.0f};
        Ground.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {40000.0f, 40000.0f, 100.0f}, .Friction = 0.9f});
    }

    /** The rover, placed at Location facing +X, and given time to settle on its wheels */
    MEntity PlaceRover(const FVector& Location)
    {
        FTransform Start;
        Start.Location = Location;
        TResult<MEntity> Placed = FOutpostSetup::PlaceRover(*World, *Prefabs, Settings.Rover, Start, Settings.StartLift);
        REQUIRE(Placed.IsOk());
        Step(1.0f);
        return Placed.GetValue();
    }

    /** A crate of the game's crate prefab, at Location */
    MEntity PlaceCrate(const FVector& Location)
    {
        TResult<MEntity> Placed = Prefabs->Instantiate(*World, Settings.Crate);
        REQUIRE(Placed.IsOk());
        Placed.GetValue().FindOrAdd<FTransformComponent>().Local.Location = Location;
        return Placed.GetValue();
    }

    /** Takes fixed steps for Seconds */
    void Step(float Seconds)
    {
        const int32 Steps = static_cast<int32>(Seconds / StepTime + 0.5f);
        for (int32 Index = 0; Index < Steps; ++Index)
        {
            World->FixedUpdate(StepTime);
        }
    }

public: // Variables
    /** The game's types */
    MComponentRegistry Types;

    /** The project's content */
    TUniquePtr<MAssetRegistry> Assets;

    /** The project's prefabs */
    TUniquePtr<MPrefabLibrary> Prefabs;

    /** The game's settings, from its setup prefab */
    FOutpostGameComponent Settings;

    /** The world */
    TUniquePtr<MWorld> World;

    /** The delivery job on it */
    MCargoDelivery* Delivery = nullptr;

    /** The length of a fixed step, in seconds */
    static constexpr float StepTime = 1.0f / 60.0f;
};

TEST_CASE("The rover drives forward on flat ground")
{
    FOutpostTest Test;
    const MEntity Rover = Test.PlaceRover(FVector{});
    MRoverController* const Controller = Rover.FindBehavior<MRoverController>();
    REQUIRE(Controller != nullptr);
    CHECK(Controller->GetWheelCount() == 6);

    // Settled on its six wheels, still
    const FTransform Settled = Rover.ComputeWorldTransform();
    CHECK(FMath::Abs(Controller->GetForwardSpeed()) < 5.0f);
    CHECK(Settled.Rotation.RotateVector(FVector::Up()).Z > 0.99f);

    // Full throttle: near top speed within four seconds, as fast as the Moon's grip allows, straight ahead and upright
    Controller->SetControls({.Throttle = 1.0f});
    Test.Step(4.0f);
    const FTransform Driven = Rover.ComputeWorldTransform();
    CHECK(Controller->GetForwardSpeed() > Controller->GetTopSpeed() * 0.85f);
    CHECK(Controller->GetForwardSpeed() < Controller->GetTopSpeed() * 1.1f);
    CHECK(Driven.Location.X - Settled.Location.X > 700.0f);
    CHECK(FMath::Abs(Driven.Location.Y - Settled.Location.Y) < 30.0f);
    CHECK(Driven.Rotation.RotateVector(FVector::Up()).Z > 0.98f);

    // Braking stops it within a few meters, and steering right turns it right
    Controller->SetControls({.Throttle = -1.0f});
    Test.Step(2.0f);
    CHECK(FMath::Abs(Controller->GetForwardSpeed()) < 220.0f);
    Controller->SetControls({.Throttle = 1.0f, .Steer = 1.0f});
    Test.Step(2.0f);
    CHECK(Rover.ComputeWorldTransform().Rotation.RotateVector(FVector::Forward()).Y > 0.3f);
}

TEST_CASE("Crates pushed into the hangar bay count as delivered, once")
{
    FOutpostTest Test;

    // A hangar as the scene shows one, dressed by the prop physics prefab
    const TArray<MEntity> Templates = Test.Prefabs->FindPath(Test.Settings.PropPhysics, "").GetChildren();
    const MEntity* const Template = Templates.FindByPredicate([](MEntity Candidate)
        { return Candidate.GetName() == "Hangar"; });
    REQUIRE(Template != nullptr);
    MEntity Hangar = Test.World->CreateEntity("Hangar");
    Hangar.Add<FTransformComponent>();
    Hangar.Add<FStaticMeshComponent>(Template->Get<FStaticMeshComponent>());
    const TResult<int32> Dressed = FOutpostSetup::AddPropPhysics(*Test.World, *Test.Prefabs, Test.Types, Test.Settings.PropPhysics);
    REQUIRE(Dressed.IsOk());
    CHECK(Dressed.GetValue() == 1);

    // One crate dropped in the bay, one out on the plain
    const MEntity Inside = Test.PlaceCrate({0.0f, 0.0f, 100.0f});
    const MEntity Outside = Test.PlaceCrate({3000.0f, 0.0f, 20.0f});
    Test.Step(2.0f);
    CHECK(Test.Delivery->GetBays().Num() == 1);
    CHECK(Test.Delivery->GetCargoCount() == 2);
    CHECK(Test.Delivery->GetDeliveredCount() == 1);
    CHECK(Inside.Get<FCargoComponent>().bDelivered);
    CHECK_FALSE(Outside.Get<FCargoComponent>().bDelivered);
    CHECK_FALSE(Test.Delivery->IsComplete());

    // A delivered crate counts once, however long it stays
    CHECK_FALSE(Test.Delivery->Deliver(Inside));
    Test.Step(2.0f);
    CHECK(Test.Delivery->GetDeliveredCount() == 1);

    // The last crate in finishes the job and stops its clock
    (void)Test.PlaceCrate({-300.0f, 200.0f, 100.0f});
    Test.Step(1.0f);
    CHECK(Test.Delivery->GetDeliveredCount() == 2);
    CHECK(Test.Delivery->GetCargoCount() == 3);
    Test.World->DestroyEntity(Outside);
    Test.Step(0.5f);
    CHECK(Test.Delivery->IsComplete());
    const float Finished = Test.Delivery->GetElapsedTime();
    Test.Step(1.0f);
    CHECK(Test.Delivery->GetElapsedTime() == doctest::Approx(Finished));
}

TEST_CASE("The autopilot drives its whole route")
{
    FOutpostTest Test;
    const TArray<FVector> Route = FOutpostSetup::ReadRoute(*Test.Prefabs, Test.Settings.AutopilotRoute);
    REQUIRE(Route.Num() >= 3);
    MEntity Rover = Test.PlaceRover(FVector{0.0f, -2000.0f, 0.0f});
    MRoverAutopilot& Autopilot = Rover.AddBehavior<MRoverAutopilot>();
    Autopilot.FollowRoute(Route, false);

    // Once round in under two minutes, then it stops on its handbrake
    float Seconds = 0.0f;
    while (Autopilot.GetLapCount() == 0 && Seconds < 120.0f)
    {
        Test.Step(1.0f);
        Seconds += 1.0f;
    }
    CHECK(Autopilot.GetLapCount() == 1);
    MESSAGE("The route took ", Seconds, " s");
    Test.Step(4.0f);
    CHECK(Rover.FindBehavior<MRoverController>()->GetControls().bHandbrake);
    CHECK(FMath::Abs(Rover.FindBehavior<MRoverController>()->GetForwardSpeed()) < 10.0f);
    CHECK(Rover.ComputeWorldTransform().Rotation.RotateVector(FVector::Up()).Z > 0.95f);
}

TEST_CASE("Reset puts an overturned rover back on its wheels")
{
    FOutpostTest Test;
    MEntity Rover = Test.PlaceRover(FVector{});
    MRoverController* const Controller = Rover.FindBehavior<MRoverController>();
    REQUIRE(Controller != nullptr);

    // Rolled onto its roof, as after a crash
    FTransformComponent& Transform = Rover.Get<FTransformComponent>();
    Transform.Local.Rotation = FRotator{.Pitch = 0.0f, .Yaw = 30.0f, .Roll = 180.0f}.ToQuat();
    Transform.Local.Location.Z += 300.0f;
    Transform.bTeleport = true;
    Test.Step(3.0f);
    CHECK(Rover.ComputeWorldTransform().Rotation.RotateVector(FVector::Up()).Z < 0.0f);

    // Reset: upright, facing the same way, on its six wheels, still
    Controller->RequestReset();
    Test.Step(3.0f);
    const FTransform Placed = Rover.ComputeWorldTransform();
    CHECK(Placed.Rotation.RotateVector(FVector::Up()).Z > 0.99f);
    CHECK(FMath::Abs(FRotator::NormalizeAxis(Placed.Rotation.ToRotator().Yaw - 30.0f)) < 3.0f);
    CHECK(FMath::Abs(Controller->GetForwardSpeed()) < 5.0f);
    for (const MEntity Wheel : Rover.GetChildren())
    {
        CHECK(FMath::Abs(Wheel.ComputeWorldTransform().Location.Z - 41.0f) < 10.0f);
    }
}
