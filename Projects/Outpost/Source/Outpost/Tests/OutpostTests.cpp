#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Delivery/Components/FCargoComponent.h"
#include "Delivery/MCargoDelivery.h"
#include "FOutpostTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Physics3D/Library/FPhysics3DContentCheck.h"
#include "Physics3D/MPhysics3D.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Reflection/Library/FPropertyText.h"
#include "Rover/MRoverAutopilot.h"
#include "Rover/MRoverController.h"
#include "Scatter/Components/ScatterComponents.h"
#include "Scenes/Library/FScene.h"
#include "Setup/Library/FOutpostSetup.h"
#include "Terrain/MTerrain.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// The expected numbers come from the tuning table in Docs/GameDesign.md

// A world with the project's prefabs, terrain and 3D physics, which the test steps as
// the application steps the game's. It gets either flat ground or the Outpost scene
class FOutpostTest final
{
public: // Functions
    /** The world and the game's settings, with nothing in the world yet */
    FOutpostTest()
    {
        MPhysics3D::RegisterComponents(Types);
        MTerrain::RegisterComponents(Types);
        FOutpostTypes::Register(Types);
        TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(ContentDirectory());
        REQUIRE(Created.IsOk());
        Assets = Created.StealValue();
        Loader = MakeUnique<MAssetLoader>(*Assets, nullptr);
        Prefabs = MakeUnique<MPrefabLibrary>(*Assets, Types);
        const TResult<FString> SettingsText = FFileSystem::ReadTextFile(FPath::Combine(ContentDirectory(), "Settings/Outpost.toml"));
        REQUIRE(SettingsText.IsOk());
        TArray<FString> Unknown;
        REQUIRE(FPropertyText::Read(FReflection::GetStruct<FOutpostGameSettings>(), &Settings, SettingsText.GetValue(), "OutpostGameSettings", &Unknown).IsOk());
        CHECK(Unknown.IsEmpty());

        World = MWorld::Create();
        World->AddSubsystem<MTerrain>(ETickGroup::PrePhysics, nullptr, Loader.Get());
        World->AddSubsystem<MPhysics3D>(ETickGroup::Physics, nullptr, Loader.Get());
    }

    /** Adds the delivery job, which counts the cargo from the first step */
    void AddDelivery()
    {
        Delivery = &World->AddSubsystem<MCargoDelivery>(ETickGroup::PostPhysics);
    }

    /** Gives the world the Moon's gravity and a slab of ground 400 m across, its top at zero */
    void AddFlatGround()
    {
        MEntity WorldSettings = World->CreateEntity("World Settings");
        WorldSettings.Add<FSceneSettingsComponent>();
        WorldSettings.Add<FPhysics3DSettings>({.Gravity = {0.0f, 0.0f, -162.0f}});
        MEntity Ground = World->CreateEntity("Ground");
        Ground.Add<FTransformComponent>().Local.Location = {0.0f, 0.0f, -50.0f};
        Ground.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {40000.0f, 40000.0f, 100.0f}, .Friction = 0.9f});
    }

    /** Loads the Outpost scene, as the level designer made it, into the world */
    void LoadOutpostScene()
    {
        const TResult<int32> Loaded = FScene::Load(*World, Types, FPath::Combine(ContentDirectory(), "Scenes/Outpost/Outpost.scene"), Prefabs.Get());
        REQUIRE(Loaded.IsOk());
    }

    /** The prefab whose source file ends with Path, such as Prefabs/Hangar/HangarBay.prefab */
    [[nodiscard]] FAssetId FindPrefab(FStringView Path) const
    {
        for (const FAssetEntry& Entry : Assets->GetEntries())
        {
            if (Entry.Type == EAssetType::Prefab && Entry.SourcePath.EndsWith(Path))
            {
                return Entry.Id;
            }
        }
        return {};
    }

    /** The rover, placed at Start, and given time to settle on its wheels */
    MEntity PlaceRover(const FTransform& Start)
    {
        TResult<MEntity> Placed = FOutpostSetup::PlaceRover(*World, *Prefabs, Settings.Rover, Start, Settings.StartLift);
        REQUIRE(Placed.IsOk());
        Step(1.0f);
        return Placed.GetValue();
    }

    /** The rover, placed at Location facing +X, and given time to settle on its wheels */
    MEntity PlaceRover(const FVector& Location)
    {
        FTransform Start;
        Start.Location = Location;
        return PlaceRover(Start);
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

    /** How many shapes the bodies of Entity and the entities under it have */
    [[nodiscard]] static int32 CountShapesUnder(const MPhysics3D& Physics, MEntity Entity)
    {
        int32 Shapes = Physics.GetShapeCount(Entity);
        for (const MEntity Child : Entity.GetChildren())
        {
            Shapes += CountShapesUnder(Physics, Child);
        }
        return Shapes;
    }

    /** The project's content folder, beside the test's binaries */
    [[nodiscard]] static FString ContentDirectory()
    {
        return FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../../Content");
    }

public: // Variables
    /** The game's types */
    MComponentRegistry Types;

    /** The project's content */
    TUniquePtr<MAssetRegistry> Assets;

    /** The meshes and height maps of colliders, read from the content as the game reads them */
    TUniquePtr<MAssetLoader> Loader;

    /** The project's prefabs */
    TUniquePtr<MPrefabLibrary> Prefabs;

    /** The game's settings, from the project's game settings file */
    FOutpostGameSettings Settings;

    /** The world */
    TUniquePtr<MWorld> World;

    /** The delivery job on it, once added */
    MCargoDelivery* Delivery = nullptr;

    /** The length of a fixed step, in seconds */
    static constexpr float StepTime = 1.0f / 60.0f;
};

// True when Entity or an entity under it has a solid collider; a sensor does not count
static bool HasColliderUnder(MEntity Entity)
{
    for (const MEntity Child : Entity.GetChildren())
    {
        const FCollider3DComponent* Collider = Child.Find<FCollider3DComponent>();
        if ((Collider != nullptr && !Collider->bSensor) || HasColliderUnder(Child))
        {
            return true;
        }
    }
    return false;
}

// Moves Entity to the world point Location, whatever its parent, at once
static void Teleport(MEntity Entity, const FVector& Location)
{
    const MEntity Parent = Entity.GetParent();
    const FTransform Frame = Parent.IsValid() ? Parent.ComputeWorldTransform() : FTransform{};
    FTransformComponent& Transform = Entity.Edit<FTransformComponent>();
    Transform.Local.Location = Frame.Rotation.Inverse().RotateVector(Location - Frame.Location);
    Transform.bTeleport = true;
}

TEST_CASE("The rover drives forward on flat ground")
{
    FOutpostTest Test;
    Test.AddFlatGround();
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

TEST_CASE("Crates pushed into the hangar bay count as delivered, once; crates already in it are stock")
{
    FOutpostTest Test;
    Test.AddFlatGround();
    Test.AddDelivery();
    const FAssetId BayPrefab = Test.FindPrefab("Prefabs/Hangar/HangarBay.prefab");
    REQUIRE(BayPrefab.IsValid());
    REQUIRE(Test.Prefabs->Instantiate(*Test.World, BayPrefab).IsOk());

    // One crate in the bay from the start, one out on the plain
    const MEntity Stock = Test.PlaceCrate({-300.0f, -200.0f, 20.0f});
    const MEntity Outside = Test.PlaceCrate({3000.0f, 0.0f, 20.0f});
    Test.Step(1.0f);
    CHECK(Test.Delivery->GetBays().Num() == 1);
    CHECK_FALSE(Stock.Has<FCargoComponent>());
    CHECK(Test.Delivery->GetStockCount() == 1);
    CHECK(Test.Delivery->GetCargoCount() == 1);
    CHECK(Test.Delivery->GetDeliveredCount() == 0);

    // A crate dropped into the bay is delivered, once, however long it stays
    const MEntity Inside = Test.PlaceCrate({200.0f, 200.0f, 100.0f});
    Test.Step(2.0f);
    CHECK(Test.Delivery->GetCargoCount() == 2);
    CHECK(Test.Delivery->GetDeliveredCount() == 1);
    CHECK(Inside.Get<FCargoComponent>().bDelivered);
    CHECK_FALSE(Outside.Get<FCargoComponent>().bDelivered);
    CHECK_FALSE(Test.Delivery->IsComplete());
    CHECK_FALSE(Test.Delivery->Deliver(Inside));
    Test.Step(2.0f);
    CHECK(Test.Delivery->GetDeliveredCount() == 1);

    // The last crate in finishes the job and stops its clock
    Teleport(Outside, {300.0f, -200.0f, 100.0f});
    Test.Step(2.0f);
    CHECK(Test.Delivery->GetDeliveredCount() == 2);
    CHECK(Test.Delivery->IsComplete());
    const float Finished = Test.Delivery->GetElapsedTime();
    Test.Step(1.0f);
    CHECK(Test.Delivery->GetElapsedTime() == doctest::Approx(Finished));
}

TEST_CASE("Every structure of the Outpost scene collides, with one set of colliders")
{
    FOutpostTest Test;
    Test.LoadOutpostScene();

    // A mesh collides by a collider of its own, or by solid colliders on entities under it, never both;
    // the terrain's chunks are made by the engine and collide through the terrain's height field
    Test.Step(FOutpostTest::StepTime);
    int32 Structures = 0;
    Test.World->Each<FStaticMeshComponent>([&Structures](MEntity Entity, const FStaticMeshComponent&)
        {
        if (Entity.GetName() == "Earth" || Entity.Has<FGeneratedComponent>())
        {
            return;
        }
        const bool bOwn = Entity.Has<FCollider3DComponent>();
        const bool bUnder = HasColliderUnder(Entity);
        INFO(Entity.GetName());
        CHECK((bOwn || bUnder));
        CHECK_FALSE((bOwn && bUnder));
        ++Structures; });
    CHECK(Structures >= 30);

    // Every collider gets its shapes, the terrain's height field too, so no mesh or height map failed, and every structure has some
    const MPhysics3D* Physics = Test.World->GetSubsystem<MPhysics3D>();
    REQUIRE(Physics != nullptr);
    Test.World->Each<FCollider3DComponent>([Physics](MEntity Entity, const FCollider3DComponent&)
        {
        INFO(Entity.GetName());
        CHECK(Physics->GetShapeCount(Entity) > 0); });
    int32 Fields = 0;
    Test.World->Each<FCollider3DComponent>([&Fields](MEntity, const FCollider3DComponent& Collider)
        { Fields += Collider.Shape == ECollider3DShape::HeightField ? 1 : 0; });
    CHECK(Fields == 1);
    Test.World->Each<FStaticMeshComponent>([Physics](MEntity Entity, const FStaticMeshComponent&)
        {
        if (Entity.GetName() != "Earth" && !Entity.Has<FGeneratedComponent>())
        {
            INFO(Entity.GetName());
            CHECK(FOutpostTest::CountShapesUnder(*Physics, Entity) > 0);
        } });
}

TEST_CASE("Every mesh and height map of the Outpost content works in the physics")
{
    MComponentRegistry Types;
    MPhysics3D::RegisterComponents(Types);
    FOutpostTypes::Register(Types);
    MJobSystem Jobs(3);
    const TResult<int32> Checked = FPhysics3DContentCheck::CheckFolder(FOutpostTest::ContentDirectory(), Types, &Jobs);
    INFO(doctest::String(Checked.IsOk() ? "" : Checked.GetError().Message.GetCStr()));
    REQUIRE(Checked.IsOk());

    // The meshes
    CHECK(Checked.GetValue() > 1);
}

TEST_CASE("The Outpost scene's crates are cargo, and its hangar bay takes them")
{
    FOutpostTest Test;
    Test.LoadOutpostScene();
    Test.AddDelivery();
    Test.Step(1.0f);

    // Two stacks of four out on the ground; the four in the hangar are stock
    CHECK(Test.Delivery->GetBays().Num() == 1);
    CHECK(Test.Delivery->GetCargoCount() == 8);
    CHECK(Test.Delivery->GetStockCount() == 4);
    CHECK(Test.Delivery->GetDeliveredCount() == 0);

    // A crate put down in the bay is delivered
    TArray<MEntity> Cargo;
    Test.World->Each<FCargoComponent>([&Cargo](MEntity Entity, const FCargoComponent&)
        { Cargo.Add(Entity); });
    REQUIRE(!Cargo.IsEmpty());
    const FVector Bay = Test.Delivery->GetBays()[0].ComputeWorldTransform().Location;
    Teleport(Cargo[0], {Bay.X, Bay.Y, 120.0f});
    Test.Step(2.0f);
    CHECK(Test.Delivery->GetDeliveredCount() == 1);
    CHECK(Cargo[0].Get<FCargoComponent>().bDelivered);
}

TEST_CASE("The autopilot drives its whole route round the Outpost scene")
{
    FOutpostTest Test;
    Test.LoadOutpostScene();
    const TArray<FVector> Route = FOutpostSetup::ReadRoute(*Test.World);
    REQUIRE(Route.Num() >= 3);
    MEntity Rover = Test.PlaceRover(FOutpostSetup::FindStart(*Test.World, Test.Settings));

    // It settles on its wheels on the terrain's height field, at the height the start's ground gives
    CHECK(Rover.ComputeWorldTransform().Location.Z == doctest::Approx(8.6626f).epsilon(0.00002));
    MRoverAutopilot& Autopilot = Rover.AddBehavior<MRoverAutopilot>();
    Autopilot.FollowRoute(Route, false);

    // Once round in under two minutes, past the buildings without anything holding it, then it stops on its handbrake
    float Seconds = 0.0f;
    while (Autopilot.GetLapCount() == 0 && Seconds < 120.0f)
    {
        Test.Step(1.0f);
        Seconds += 1.0f;
    }
    CHECK(Autopilot.GetLapCount() == 1);
    MESSAGE("The route took ", Seconds, " s, with ", Autopilot.GetBackOutCount(), " back-outs");
    CHECK(Autopilot.GetBackOutCount() == 0);
    Test.Step(4.0f);
    CHECK(Rover.FindBehavior<MRoverController>()->GetControls().bHandbrake);
    CHECK(FMath::Abs(Rover.FindBehavior<MRoverController>()->GetForwardSpeed()) < 10.0f);
    CHECK(Rover.ComputeWorldTransform().Rotation.RotateVector(FVector::Up()).Z > 0.95f);
}

TEST_CASE("Reset puts an overturned rover back on its wheels")
{
    FOutpostTest Test;
    Test.AddFlatGround();
    MEntity Rover = Test.PlaceRover(FVector{});
    MRoverController* const Controller = Rover.FindBehavior<MRoverController>();
    REQUIRE(Controller != nullptr);

    // Rolled onto its roof, as after a crash
    FTransformComponent& Transform = Rover.Edit<FTransformComponent>();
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

// A slab of ground with a rock scatter on it, in a world of the registry Types
class FScatterTestWorld final
{
public: // Functions
    /** Fills World with the ground and a scatter of Count rocks */
    static MEntity Fill(MWorld& World, int32 Count)
    {
        const MEntity Ground = World.CreateEntity("Ground");
        Ground.SetId(FEntityId::New());
        Ground.Add<FTransformComponent>().Local.Location = {0.0f, 0.0f, -50.0f};
        Ground.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {40000.0f, 40000.0f, 100.0f}});
        const MEntity Scatter = World.CreateEntity("Scatter");
        Scatter.Add<FTransformComponent>();
        FRockScatterComponent& Settings = Scatter.Add<FRockScatterComponent>();
        Settings.Ground.Id = Ground.GetId();
        Settings.Area = {4000.0f, 4000.0f};
        Settings.Count = Count;
        Settings.Meshes.SetNum(2);
        Settings.Meshes[0].Mesh = FAssetId::New();
        Settings.Meshes[1].Mesh = FAssetId::New();
        Settings.Meshes[1].Weight = 3.0f;
        return Scatter;
    }

    /** The local transforms of Scatter's generated children, in order */
    [[nodiscard]] static TArray<FTransform> GetRocks(MEntity Scatter)
    {
        TArray<FTransform> Rocks;
        for (const MEntity Child : Scatter.GetChildren())
        {
            if (Child.Has<FGeneratedComponent>())
            {
                Rocks.Add(Child.Get<FTransformComponent>().Local);
            }
        }
        return Rocks;
    }
};

TEST_CASE("A rock scatter places the same rocks in an editor's world as in a game's, and again when it changes")
{
    TUniquePtr<MAssetRegistry> Assets = MAssetRegistry::Create(FOutpostTest::ContentDirectory()).StealValue();
    MAssetLoader Loader(*Assets, nullptr);
    MComponentRegistry Types;
    MPhysics3D::RegisterComponents(Types);
    MPhysics3D::RegisterSubsystem(Types, nullptr, &Loader, nullptr);
    FOutpostTypes::Register(Types);

    TUniquePtr<MWorld> Game = MWorld::Create(&Types);
    const MEntity Played = FScatterTestWorld::Fill(*Game, 60);
    for (int32 Step = 0; Step < 2; ++Step)
    {
        Game->FixedUpdate(1.0f / 60.0f);
    }
    TUniquePtr<MWorld> Edited = MWorld::Create(&Types, EWorldKind::Edit);
    const MEntity Shown = FScatterTestWorld::Fill(*Edited, 60);
    Edited->EditUpdate(1.0f / 60.0f);

    const TArray<FTransform> PlayedRocks = FScatterTestWorld::GetRocks(Played);
    CHECK(PlayedRocks.Num() > 30);
    CHECK(FScatterTestWorld::GetRocks(Shown) == PlayedRocks);

    // An edit places them again; nothing changed, nothing moves
    const TArray<MEntity> Before = Shown.GetChildren();
    Edited->EditUpdate(1.0f / 60.0f);
    CHECK(Shown.GetChildren() == Before);
    Shown.Edit<FRockScatterComponent>().Count = 10;
    Edited->EditUpdate(1.0f / 60.0f);
    CHECK(FScatterTestWorld::GetRocks(Shown).Num() <= 10);
    CHECK_FALSE(Before[0].IsValid());
}
