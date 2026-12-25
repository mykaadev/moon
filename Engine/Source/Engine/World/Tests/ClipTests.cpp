#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Clips/Components/ClipComponents.h"
#include "Clips/Library/FBoneAttachments.h"
#include "Clips/MBoneAttachments.h"
#include "Clips/MClips.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Meshes/Data/FMeshPose.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

/** A mesh of one bone with two clips of 2 seconds: Rise takes it up by 100 cm, and Slide along X */
static FMeshData MakeTestMesh()
{
    FMeshData Mesh;
    Mesh.Vertices.SetNum(3);
    Mesh.Vertices[1].Position = FVector(10.0f, 0.0f, 0.0f);
    Mesh.Vertices[2].Position = FVector(0.0f, 10.0f, 0.0f);
    Mesh.Indices = {0, 1, 2};
    Mesh.BoundsMax = FVector(10.0f, 10.0f, 0.0f);
    Mesh.Nodes.Emplace().Name = "Root";
    FMeshBone& Bone = Mesh.Bones.Emplace();
    Bone.Node = 0;
    Bone.BoundsMax = Mesh.BoundsMax;
    Mesh.Weights.SetNum(3);
    for (FMeshWeights& Weights : Mesh.Weights)
    {
        Weights.Weights[0] = static_cast<uint16>(FMeshWeights::Whole);
    }
    for (const FVector& End : {FVector(0.0f, 0.0f, 100.0f), FVector(100.0f, 0.0f, 0.0f)})
    {
        FMeshClip& Clip = Mesh.Clips.Emplace();
        Clip.Name = End.Z > 0.0f ? "Rise" : "Slide";
        Clip.Length = 2.0f;
        FMeshTrack& Track = Clip.Tracks.Emplace();
        Track.LocationTimes = {0, 2};
        Track.Locations = {FVector(), End};
    }
    return Mesh;
}

/** Where the first bone of Entity takes the middle of its mesh; far below when it is in no pose */
static FVector GetBonePlace(MEntity Entity)
{
    const FPoseComponent* const Pose = Entity.FindComponent<FPoseComponent>();
    return Pose != nullptr ? Pose->Pose->Bones[0].TransformPoint(FVector()) : FVector(0.0f, 0.0f, -1000.0f);
}

TEST_CASE("A clip starts again or stays at its end, and plays backward")
{
    CHECK(MClips::GetTimeIn(2.0f, 1.5f, true) == doctest::Approx(1.5f));
    CHECK(MClips::GetTimeIn(2.0f, 4.5f, true) == doctest::Approx(0.5f));
    CHECK(MClips::GetTimeIn(2.0f, -0.5f, true) == doctest::Approx(1.5f));
    CHECK(MClips::GetTimeIn(2.0f, 4.5f, false) == 2.0f);
    CHECK(MClips::GetTimeIn(2.0f, -0.5f, false) == 0.0f);
    CHECK(MClips::GetTimeIn(0.0f, 3.0f, true) == 0.0f);
}

TEST_CASE("An entity with a clip gets the pose that is due, and loses it with the clip")
{
    MAssetTypes AssetTypes;
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonClipTest-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Directory, AssetTypes).StealValue();
    MAssetLoader Loader(*Registry, nullptr);
    const FAssetId Id = FAssetId::New();
    Loader.AddMeshData(Id, MakeTestMesh());
    MSession Session;
    Session.Seed(Loader);
    Session.Start();
    {
        TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldType::Game, &Session);
        World->AddSubsystem<MClips>(ETickGroup::Late);
        const MEntity Hero = World->CreateEntity("Hero");
        Hero.AddComponent<FStaticMeshComponent>().Mesh = Id;
        Hero.AddComponent<FClipComponent>();
        World->FixedUpdate(0.5f);
        World->Update(0.5f);
        CHECK(GetBonePlace(Hero).Equals(FVector(0.0f, 0.0f, 25.0f), 0.01f));

        // The box around it has the corners where they are now
        CHECK(Hero.FindComponent<FPoseComponent>()->Pose->BoundsMax.Z == doctest::Approx(25.0f));

        // Half way between two steps it is half way between their poses
        World->FixedUpdate(0.5f);
        World->Update(0.25f, 0.5f);
        CHECK(GetBonePlace(Hero).Equals(FVector(0.0f, 0.0f, 37.5f), 0.01f));
        Hero.EditComponent<FClipComponent>().Time = 0.5f;

        // What stands still keeps the pose it has
        Hero.EditComponent<FClipComponent>().bPlaying = false;
        World->FixedUpdate(0.5f);
        World->Update(0.5f);
        const FMeshPose* const Kept = Hero.FindComponent<FPoseComponent>()->Pose.Get();
        World->FixedUpdate(0.5f);
        World->Update(0.5f);
        CHECK(Hero.FindComponent<FPoseComponent>()->Pose.Get() == Kept);

        // Another clip shows at once, also when it is written in small letters
        Hero.EditComponent<FClipComponent>().Clip = "slide";
        World->FixedUpdate(0.5f);
        World->Update(0.5f);
        CHECK(GetBonePlace(Hero).Equals(FVector(25.0f, 0.0f, 0.0f), 0.01f));

        // Without a clip of that name, or without a clip, the mesh is at rest
        Hero.EditComponent<FClipComponent>().Clip = "Fly";
        World->FixedUpdate(0.5f);
        World->Update(0.5f);
        CHECK_FALSE(Hero.HasComponent<FPoseComponent>());
        Hero.EditComponent<FClipComponent>().Clip = "Rise";
        World->FixedUpdate(0.5f);
        World->Update(0.5f);
        CHECK(Hero.HasComponent<FPoseComponent>());
        Hero.RemoveComponent<FClipComponent>();
        World->FixedUpdate(0.5f);
        World->Update(0.5f);
        CHECK_FALSE(Hero.HasComponent<FPoseComponent>());
    }
    Session.Stop();
    (void)FFileSystem::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("What is attached to a bone moves with it, and keeps its own offset")
{
    MAssetTypes AssetTypes;
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonClipTest-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Directory, AssetTypes).StealValue();
    MAssetLoader Loader(*Registry, nullptr);
    const FAssetId Id = FAssetId::New();
    Loader.AddMeshData(Id, MakeTestMesh());
    MSession Session;
    Session.Seed(Loader);
    Session.Start();
    {
        // It is registered before what plays clips and still runs after it
        MComponentRegistry Types;
        MBoneAttachments::RegisterSubsystem(Types);
        MClips::RegisterSubsystem(Types);
        const TUniquePtr<MWorld> World = MWorld::Create(&Types, EWorldType::Game, &Session);
        const MEntity Hero = World->CreateEntity("Hero");
        Hero.FindOrAddComponent<FTransformComponent>().Local.Location = FVector(1000.0f, 0.0f, 0.0f);
        Hero.AddComponent<FStaticMeshComponent>().Mesh = Id;
        Hero.AddComponent<FClipComponent>();
        const MEntity Sword = World->CreateEntity("Sword");
        Sword.SetParent(Hero);
        CHECK(FBoneAttachments::Attach(Sword, "Root"));
        Sword.EditComponent<FTransformComponent>().Local.Location = FVector(0.0f, 5.0f, 0.0f);
        World->FixedUpdate(0.5f);
        CHECK(Sword.GetComponent<FTransformComponent>().World.Location.Equals(FVector(1000.0f, 5.0f, 25.0f), 0.01f));
        CHECK(Sword.ComputeWorldTransform().Location.Equals(FVector(1000.0f, 5.0f, 25.0f), 0.01f));
        CHECK_FALSE(World->FindStaleTransform().IsValid());
        World->FixedUpdate(0.5f);
        CHECK(Sword.GetComponent<FTransformComponent>().World.Location.Equals(FVector(1000.0f, 5.0f, 50.0f), 0.01f));

        // A place in the world is made relative to the bone
        Sword.SetWorldPlace(FVector(1000.0f, 0.0f, 60.0f), FQuat::Identity());
        CHECK(Sword.GetComponent<FTransformComponent>().Local.Location.Equals(FVector(0.0f, 0.0f, 10.0f), 0.01f));

        // Without the component it is relative to its parent again
        Sword.RemoveComponent<FBoneAttachmentComponent>();
        World->FixedUpdate(0.5f);
        CHECK(Sword.GetComponent<FTransformComponent>().World.Location.Equals(FVector(1000.0f, 0.0f, 10.0f), 0.01f));
    }
    Session.Stop();
    (void)FFileSystem::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("A world that is edited shows a clip at its start time, and the time stands still")
{
    MAssetTypes AssetTypes;
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonClipTest-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Directory, AssetTypes).StealValue();
    MAssetLoader Loader(*Registry, nullptr);
    const FAssetId Id = FAssetId::New();
    Loader.AddMeshData(Id, MakeTestMesh());
    MSession Session;
    Session.Seed(Loader);
    Session.Start();
    {
        // The world makes what plays clips itself, with the first clip
        MComponentRegistry Types;
        MClips::RegisterSubsystem(Types);
        const TUniquePtr<MWorld> World = MWorld::Create(&Types, EWorldType::Edit, &Session);
        const MEntity Hero = World->CreateEntity("Hero");
        Hero.AddComponent<FStaticMeshComponent>().Mesh = Id;
        Hero.AddComponent<FClipComponent>().Time = 1.0f;
        World->EditUpdate(0.5f);
        World->EditUpdate(0.5f);
        CHECK(GetBonePlace(Hero).Equals(FVector(0.0f, 0.0f, 50.0f), 0.01f));
        CHECK(Hero.FindComponent<FClipComponent>()->Time == 1.0f);
    }
    Session.Stop();
    (void)FFileSystem::DeleteDirectoryRecursively(Directory);
}
