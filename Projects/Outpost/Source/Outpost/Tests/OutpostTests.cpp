#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "ContentChecks/Library/FPhysics3DContentCheck.h"
#include "Delivery/Components/FCargoComponent.h"
#include "Delivery/MCargoDelivery.h"
#include "FOutpostTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "Meshes/Data/FMeshData.h"
#include "Meshes/Library/FMeshes.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Physics3D/MPhysics3D.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Reflection/Library/FPropertyText.h"
#include "Rover/MRoverAutopilot.h"
#include "Rover/MRoverController.h"
#include "Scenes/Library/FScene.h"
#include "Setup/Library/FOutpostSetup.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/MScatter.h"
#include "Terrain/MTerrain.h"
#include "World/FWorldAssetTypes.h"
#include "World/MSession.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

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
        MScatter::RegisterComponents(Types);
        FOutpostTypes::Register(Types);
        TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(ContentDirectory(), FTestRegistries::GetLinked().GetRegistry<MAssetTypes>());
        REQUIRE(Created.IsOk());
        Assets = Created.StealValue();
        Loader = MakeUnique<MAssetLoader>(*Assets, nullptr);
        Session.Seed(*Assets);
        Session.Seed(Types);
        Session.Seed(*Loader);
        Prefabs = &Session.AddSubsystem<MPrefabLibrary>(EFramePhase::BeforeRender);
        Session.Start();
        const TResult<FString> SettingsText = FFileSystem::ReadTextFile(FPath::Combine(ContentDirectory(), "Settings/Outpost.toml"));
        REQUIRE(SettingsText.IsOk());
        TArray<FString> Unknown;
        REQUIRE(FPropertyText::Read(FReflection::GetStruct<FOutpostGameSettings>(), &Settings, SettingsText.GetValue(), "OutpostGameSettings", &Unknown).IsOk());
        CHECK(Unknown.IsEmpty());

        World = MWorld::Create(nullptr, EWorldType::Game, &Session);
        World->AddSubsystem<MTerrain>(ETickGroup::PrePhysics);
        World->AddSubsystem<MPhysics3D>(ETickGroup::Physics);
    }

    /** Adds the scatters' subsystem, which places the rocks as the world starts */
    void AddScatter()
    {
        World->AddSubsystem<MScatter>(ETickGroup::PrePhysics);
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
        WorldSettings.AddComponent<FSceneSettingsComponent>();
        WorldSettings.AddComponent<FPhysics3DSettings>({.Gravity = {0.0f, 0.0f, -162.0f}});
        MEntity Ground = World->CreateEntity("Ground");
        Ground.AddComponent<FTransformComponent>().Local.Location = {0.0f, 0.0f, -50.0f};
        Ground.AddComponent<FCollider3DComponent>({.Shape = ECollider3DShape::Box, .Size = {40000.0f, 40000.0f, 100.0f}, .Friction = 0.9f});
    }

    /** Loads the Outpost scene, as the level designer made it, into the world */
    void LoadOutpostScene()
    {
        const TResult<int32> Loaded = FScene::Load(*World, Types, FPath::Combine(ContentDirectory(), "Scenes/Outpost/Outpost.scene"), Prefabs);
        REQUIRE(Loaded.IsOk());
    }

    /** The prefab whose source file ends with Path, such as Prefabs/Hangar/HangarBay.prefab */
    [[nodiscard]] FAssetId FindPrefab(FStringView Path) const
    {
        for (const FAssetEntry& Entry : Assets->GetEntries())
        {
            if (Entry.Type == FWorldAssetTypes::Prefab && Entry.SourcePath.EndsWith(Path))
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
        Placed.GetValue().FindOrAddComponent<FTransformComponent>().Local.Location = Location;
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

    /** True when an entity under Entity has a solid collider; a sensor does not count */
    [[nodiscard]] static bool HasColliderUnder(MEntity Entity)
    {
        for (const MEntity Child : Entity.GetChildren())
        {
            const FCollider3DComponent* Collider = Child.FindComponent<FCollider3DComponent>();
            if ((Collider != nullptr && !Collider->bSensor) || HasColliderUnder(Child))
            {
                return true;
            }
        }
        return false;
    }

    /** Moves Entity to the world point Location, whatever its parent, at once */
    static void Teleport(MEntity Entity, const FVector& Location)
    {
        const MEntity Parent = Entity.GetParent();
        const FTransform Frame = Parent.IsValid() ? Parent.ComputeWorldTransform() : FTransform{};
        FTransformComponent& Transform = Entity.EditComponent<FTransformComponent>();
        Transform.Local.Location = Frame.Rotation.Inverse().RotateVector(Location - Frame.Location);
        Transform.bTeleport = true;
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

    /** The project's assets and types, and the prefab library that finds them */
    MSession Session;

    /** The project's prefabs, a subsystem of the session */
    MPrefabLibrary* Prefabs = nullptr;

    /** The game's settings, from the project's game settings file */
    FOutpostGameSettings Settings;

    /** The world */
    TUniquePtr<MWorld> World;

    /** The delivery job on it, once added */
    MCargoDelivery* Delivery = nullptr;

    /** The length of a fixed step, in seconds */
    static constexpr float StepTime = 1.0f / 60.0f;
};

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
    CHECK_FALSE(Stock.HasComponent<FCargoComponent>());
    CHECK(Test.Delivery->GetStockCount() == 1);
    CHECK(Test.Delivery->GetCargoCount() == 1);
    CHECK(Test.Delivery->GetDeliveredCount() == 0);

    // A crate dropped into the bay is delivered, once, however long it stays
    const MEntity Inside = Test.PlaceCrate({200.0f, 200.0f, 100.0f});
    Test.Step(2.0f);
    CHECK(Test.Delivery->GetCargoCount() == 2);
    CHECK(Test.Delivery->GetDeliveredCount() == 1);
    CHECK(Inside.GetComponent<FCargoComponent>().bDelivered);
    CHECK_FALSE(Outside.GetComponent<FCargoComponent>().bDelivered);
    CHECK_FALSE(Test.Delivery->IsComplete());
    CHECK_FALSE(Test.Delivery->Deliver(Inside));
    Test.Step(2.0f);
    CHECK(Test.Delivery->GetDeliveredCount() == 1);

    // The last crate in finishes the job and stops its clock
    FOutpostTest::Teleport(Outside, {300.0f, -200.0f, 100.0f});
    Test.Step(2.0f);
    CHECK(Test.Delivery->GetDeliveredCount() == 2);
    CHECK(Test.Delivery->IsComplete());
    const float Finished = Test.Delivery->GetElapsedTime();
    Test.Step(1.0f);
    CHECK(Test.Delivery->GetElapsedTime() == doctest::Approx(Finished));
}

TEST_CASE("Every structure of the Outpost scene collides, with one set of colliders, and its scatters place about 21,000 rocks")
{
    FOutpostTest Test;
    Test.AddScatter();
    Test.LoadOutpostScene();

    // A mesh collides by a collider of its own, or by solid colliders on entities under it, never both;
    // the terrain's chunks are made by the engine and collide through the terrain's height field
    Test.Step(FOutpostTest::StepTime);
    int32 Structures = 0;
    const auto CheckStructure = [&Structures](MEntity Entity, const FStaticMeshComponent& Mesh)
    {
        // A moving part of a mesh is drawn on its own; the entity of the mesh's body collides
        if (Entity.GetName() == "Earth" || Entity.HasComponent<FGeneratedComponent>() || !Mesh.Part.IsEmpty())
        {
            return;
        }
        const bool bOwn = Entity.HasComponent<FCollider3DComponent>();
        const bool bUnder = FOutpostTest::HasColliderUnder(Entity);
        INFO(Entity.GetName());
        CHECK((bOwn || bUnder));
        CHECK_FALSE((bOwn && bUnder));
        ++Structures;
    };
    Test.World->Each<FStaticMeshComponent>(CheckStructure);
    CHECK(Structures >= 30);

    // Every collider gets its shapes, the terrain's height field too, so no mesh or height map failed, and every structure has some
    const MPhysics3D* Physics = Test.World->FindSubsystem<MPhysics3D>();
    REQUIRE(Physics != nullptr);
    int32 Fields = 0;
    const auto CheckCollider = [Physics, &Fields](MEntity Entity, const FCollider3DComponent& Collider)
    {
        INFO(Entity.GetName());
        CHECK(Physics->GetShapeCount(Entity) > 0);
        Fields += Collider.Shape == ECollider3DShape::HeightField ? 1 : 0;
    };
    Test.World->Each<FCollider3DComponent>(CheckCollider);
    CHECK(Fields == 1);
    const auto CheckShapes = [Physics](MEntity Entity, const FStaticMeshComponent& Mesh)
    {
        if (Entity.GetName() != "Earth" && !Entity.HasComponent<FGeneratedComponent>() && Mesh.Part.IsEmpty())
        {
            INFO(Entity.GetName());
            CHECK(FOutpostTest::CountShapesUnder(*Physics, Entity) > 0);
        }
    };
    Test.World->Each<FStaticMeshComponent>(CheckShapes);

    // The scatters' rocks, every one with a mesh of the content; the boulders collide, so their hulls were checked above
    int32 Rocks = 0;
    const auto CountRocks = [&Test, &Rocks](MEntity Scatter, const FScatterComponent& Component)
    {
        for (const FScatterMesh& Type : Component.Meshes)
        {
            INFO(Type.Mesh.ToString().GetCStr());
            CHECK(Test.Assets->FindAsset(Type.Mesh) != nullptr);
        }
        for (const MEntity Child : Scatter.GetChildren())
        {
            Rocks += Child.HasComponent<FGeneratedComponent>() ? 1 : 0;
        }
    };
    Test.World->Each<FScatterComponent>(CountRocks);
    MESSAGE("The scatters placed ", Rocks, " rocks");
    CHECK(static_cast<float>(Rocks) == doctest::Approx(21000.0f).epsilon(0.15));
}

TEST_CASE("Every mesh and height map of the Outpost content works in the physics")
{
    MComponentRegistry Types;
    MPhysics3D::RegisterComponents(Types);
    FOutpostTypes::Register(Types);
    MJobSystem Jobs(3);
    const TResult<int32> Checked = FPhysics3DContentCheck::CheckFolder(FOutpostTest::ContentDirectory(), FTestRegistries::GetLinked().GetRegistry<MAssetTypes>(), Types, &Jobs);
    INFO(doctest::String(Checked.IsOk() ? "" : Checked.GetError().Message.GetCStr()));
    REQUIRE(Checked.IsOk());

    // The meshes
    CHECK(Checked.GetValue() > 1);
}

TEST_CASE("Every Outpost model has its full material, tangents and simpler levels within their share")
{
    FOutpostTest Test;
    int32 Models = 0;
    for (const FAssetEntry& Entry : Test.Assets->GetEntries())
    {
        // The Earth is one sphere with one image, seen only from far away
        const FString Name = FPath::GetBaseFileName(Entry.SourcePath);
        if (Entry.Type != FAssetsAssetTypes::Mesh || Name == "Earth")
        {
            continue;
        }
        INFO(Name);
        const TResult<TSharedPtr<const FMeshData>> Data = Test.Loader->LoadMeshData(Entry.Id);
        REQUIRE(Data.IsOk());
        const FMeshData& Mesh = **Data;
        CHECK_FALSE(Mesh.Tangents.IsEmpty());

        // Rocks keep one roughness and no metal; everything else reads both from an image
        const bool bRock = Name.StartsWith("Rock") || Name.StartsWith("Boulder");
        int32 Triangles[3] = {};
        for (const FMeshSection& Section : Mesh.Sections)
        {
            const FMeshMaterial& Material = Mesh.Materials[Section.Material];
            CHECK(Material.NormalImage != -1);
            CHECK((Material.MetalRoughImage != -1) != bRock);
            REQUIRE(Section.Lod < 3);
            Triangles[Section.Lod] += static_cast<int32>(Section.IndexCount / 3);
        }
        CHECK(Triangles[1] > 0);
        CHECK(Triangles[1] <= Triangles[0] * 52 / 100);
        CHECK(Triangles[2] > 0);
        CHECK(Triangles[2] <= Triangles[0] * 27 / 100);
        ++Models;

        // The hangar's thin frames keep their shape, so its levels stray little and show near
        if (Name == "Hangar")
        {
            REQUIRE(Mesh.LodErrors.Num() == 3);
            CHECK(Mesh.LodErrors[1] < 5.0f);
            CHECK(Mesh.LodErrors[2] < 10.0f);
        }
    }
    CHECK(Models == 19);
}

TEST_CASE("Every part the Outpost scene draws is a part of its mesh, and the comms dish sweeps its parts")
{
    FOutpostTest Test;
    Test.LoadOutpostScene();
    int32 Parts = 0;
    const auto CheckPart = [&Test, &Parts](MEntity Entity, const FStaticMeshComponent& Mesh)
    {
        if (Mesh.Part.IsEmpty())
        {
            return;
        }
        INFO(Entity.GetName(), " draws ", Mesh.Part);
        const TResult<TSharedPtr<const FMeshData>> Data = Test.Loader->LoadMeshData(Mesh.Mesh);
        REQUIRE(Data.IsOk());
        CHECK(FMeshes::FindPart(**Data, Mesh.Part) != -1);
        ++Parts;
    };
    Test.World->Each<FStaticMeshComponent>(CheckPart);
    CHECK(Parts >= 2);

    // The mount turns about up and the dish tilts, both from where the scene put them
    const MEntity Mount = Test.World->FindEntity("Mount");
    const MEntity Dish = Test.World->FindEntity("Dish");
    REQUIRE(Mount.IsValid());
    REQUIRE(Dish.IsValid());
    const FQuat MountRest = Mount.GetComponent<FTransformComponent>().Local.Rotation;
    const FQuat DishRest = Dish.GetComponent<FTransformComponent>().Local.Rotation;
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Test.World->Update(1.0f / 30.0f);
    }
    CHECK_FALSE(Mount.GetComponent<FTransformComponent>().Local.Rotation.Equals(MountRest));
    CHECK_FALSE(Dish.GetComponent<FTransformComponent>().Local.Rotation.Equals(DishRest));
    CHECK(Mount.GetComponent<FTransformComponent>().Local.Location.Equals({0.0f, 0.0f, 460.0f}));
}

TEST_CASE("The habitat's hatch hangs on its art's hinge, swings out for the rover in the airlock's sensor, not for a "
          "crate, and shuts once the rover has left")
{
    FOutpostTest Test;
    Test.LoadOutpostScene();
    const MEntity Airlock = Test.World->FindEntity("Airlock");
    const MEntity Hatch = Test.World->FindEntity("Hatch");
    REQUIRE(Airlock.IsValid());
    REQUIRE(Hatch.IsValid());
    const auto Run = [&Test](float Seconds)
    {
        for (int32 Frame = 0; Frame < static_cast<int32>(Seconds * 30.0f); ++Frame)
        {
            Test.Step(1.0f / 30.0f);
            Test.World->Update(1.0f / 30.0f);
        }
    };

    // The scene places the hatch where the habitat's art puts its PART_Hatch node, so the hatch turns about the hinge
    const FStaticMeshComponent& Mesh = Hatch.GetComponent<FStaticMeshComponent>();
    const TResult<TSharedPtr<const FMeshData>> Data = Test.Loader->LoadMeshData(Mesh.Mesh);
    REQUIRE(Data.IsOk());
    const int32 Part = FMeshes::FindPart(**Data, Mesh.Part);
    REQUIRE(Part != -1);
    const FTransform Hinge = FMeshes::GetNodeTransform(**Data, (*Data)->Parts[Part].Node);
    CHECK(Hatch.GetComponent<FTransformComponent>().Local.Location.Equals(Hinge.Location, 0.5f));

    // A crate in the sensor keeps it shut
    const FQuat Shut = Hatch.GetComponent<FTransformComponent>().Local.Rotation;
    const FVector Sensor = Airlock.ComputeWorldTransform().Location;
    Test.PlaceCrate(Sensor + FVector{0.0f, 0.0f, 50.0f});
    Run(2.0f);
    CHECK(Hatch.GetComponent<FTransformComponent>().Local.Rotation.Equals(Shut));

    // The rover opens it the whole way, its free edge swinging out of the habitat, along the habitat's +X
    const MEntity Rover = Test.PlaceRover(Sensor);
    Run(3.0f);
    const FQuat Open = Hatch.GetComponent<FTransformComponent>().Local.Rotation;
    CHECK(Open.Equals(Shut * FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(100.0f)), 1.0e-3f));
    const FVector Middle = ((*Data)->Parts[Part].BoundsMin + (*Data)->Parts[Part].BoundsMax) * 0.5f;
    CHECK(Open.RotateVector(Middle).X > Shut.RotateVector(Middle).X + 10.0f);

    // Driven away, it shuts, though the crate is still inside
    FOutpostTest::Teleport(Rover, Sensor + FVector{0.0f, 0.0f, 5000.0f});
    Run(3.0f);
    CHECK(Hatch.GetComponent<FTransformComponent>().Local.Rotation.Equals(Shut));
}

TEST_CASE("The rover starts at the Outpost scene's player start, facing the way it faces")
{
    FOutpostTest Test;
    Test.LoadOutpostScene();
    REQUIRE(Test.World->FindEntity(Test.Settings.PlayerStartName).IsValid());
    const FTransform Start = FOutpostSetup::FindStart(*Test.World, Test.Settings);
    CHECK(Start.Location.Equals({-400.0f, 400.0f, 50.0f}));
    CHECK(Start.Rotation.ToRotator().Yaw == doctest::Approx(28.0f).epsilon(0.001));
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
    {
        Cargo.Add(Entity);
    });
    REQUIRE(!Cargo.IsEmpty());
    const FVector Bay = Test.Delivery->GetBays()[0].ComputeWorldTransform().Location;
    FOutpostTest::Teleport(Cargo[0], {Bay.X, Bay.Y, 120.0f});
    Test.Step(2.0f);
    CHECK(Test.Delivery->GetDeliveredCount() == 1);
    CHECK(Cargo[0].GetComponent<FCargoComponent>().bDelivered);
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
    FTransformComponent& Transform = Rover.EditComponent<FTransformComponent>();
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
