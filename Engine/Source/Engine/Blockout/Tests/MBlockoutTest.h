#pragma once

#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Blockout/BlockoutForms.h"
#include "Blockout/MBlockout.h"
#include "Components/Data/Components.h"
#include "Components/Library/FGeneratedChildren.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "Physics3D/MPhysics3D.h"
#include "World/MSession.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// A session over an empty content folder, and a world with blockout meshes and physics
class MBlockoutTest final
{
public: // Functions
    /** Makes the folder, the session and a world of Type, whose meshes are built on Jobs, or at once without them */
    explicit MBlockoutTest(EWorldType Type = EWorldType::Game, MJobSystem* Jobs = nullptr)
        : Path(FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid())))
    {
        REQUIRE(FFileSystem::CreateDirectories(Path).IsOk());
        FAssetsAssetTypes::Register(Types);
        Registry = MAssetRegistry::Create(Path, Types).StealValue();
        Loader = MakeUnique<MAssetLoader>(*Registry, nullptr);
        Session.Seed(*Registry);
        Session.Seed(*Loader);
        if (Jobs != nullptr)
        {
            Session.Seed(*Jobs);
        }
        Session.Start();
        World = MWorld::Create(nullptr, Type, &Session);
        Physics = &World->AddSubsystem<MPhysics3D>(ETickGroup::Physics);
        Blockout = &World->AddSubsystem<MBlockout>(ETickGroup::PrePhysics);
    }

    /** Deletes the folder */
    ~MBlockoutTest()
    {
        World.Reset();
        Session.Stop();
        (void)FFileSystem::DeleteDirectoryRecursively(Path);
    }

    /** An entity with a box of Size, whose lowest side has its middle at Location */
    [[nodiscard]] MEntity MakeBox(const FVector& Location, const FVector& Size) const
    {
        const MEntity Entity = World->CreateEntity("Box");
        Entity.AddComponent<FTransformComponent>().Local.Location = Location;
        FBlockoutMeshComponent Mesh;
        Mesh.Solid = FBlockoutBox().Make(Size);
        Entity.AddComponent(Mesh);
        return Entity;
    }

    /** A body at Location with a collider of Shape, 50 cm from its middle to its lowest point */
    [[nodiscard]] MEntity MakeBody(const FVector& Location, ECollider3DShape Shape) const
    {
        const MEntity Entity = World->CreateEntity("Body");
        Entity.AddComponent<FTransformComponent>().Local.Location = Location;
        Entity.AddComponent<FBody3DComponent>();
        FCollider3DComponent Collider;
        Collider.Shape = Shape;
        Collider.Radius = Shape == ECollider3DShape::Capsule ? 25.0f : 50.0f;
        Collider.Height = 100.0f;
        Collider.Size = FVector(100.0f, 100.0f, 100.0f);
        Entity.AddComponent(Collider);
        return Entity;
    }

    /** Takes Steps steps: each a fixed step and a frame of a game, or a frame of an editor */
    void Step(int32 Steps = 1) const
    {
        for (int32 Index = 0; Index < Steps; ++Index)
        {
            if (World->GetType() == EWorldType::Edit)
            {
                World->EditUpdate(1.0f / 60.0f);
                continue;
            }
            World->FixedUpdate(1.0f / 60.0f);
            World->Update(1.0f / 60.0f);
        }
    }

    /** How many corners the mesh has that Child draws */
    [[nodiscard]] int32 CountCorners(MEntity Child) const
    {
        return Loader->LoadMeshData(Child.GetComponent<FStaticMeshComponent>().Mesh).GetValue()->Vertices.Num();
    }

public: // Variables
    /** The content folder */
    FString Path;

    /** What the session holds */
    MAssetTypes Types;
    TUniquePtr<MAssetRegistry> Registry;
    TUniquePtr<MAssetLoader> Loader;
    MSession Session;

    /** The world and its subsystems */
    TUniquePtr<MWorld> World;
    MPhysics3D* Physics = nullptr;
    MBlockout* Blockout = nullptr;
};
