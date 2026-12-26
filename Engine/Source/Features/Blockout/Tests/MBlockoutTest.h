#pragma once

#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Blockout/Components/CBlockoutMeshComponent.h"
#include "Blockout/Subsystems/SBlockoutSubsystem.h"
#include "Blockout/Types/BlockoutForms.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Libraries/LGeneratedChildrenLibrary.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"

#include <doctest/doctest.h>

// A session over an empty content folder, and a world with blockout meshes and physics
class MBlockoutTest final
{
public: // Functions
    /** Makes the folder, the session and a world of Type, whose meshes are built on Jobs, or at once without them */
    explicit MBlockoutTest(EWorldType Type = EWorldType::Game, MJobSystem* Jobs = nullptr)
        : Path(LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid())))
    {
        REQUIRE(LFileSystemLibrary::CreateDirectories(Path).IsOk());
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
        Physics = &World->AddSubsystem<SPhysics3DSubsystem>(ETickGroup::Physics);
        Blockout = &World->AddSubsystem<SBlockoutSubsystem>(ETickGroup::PrePhysics);
    }

    /** Deletes the folder */
    ~MBlockoutTest()
    {
        World.Reset();
        Session.Stop();
        (void)LFileSystemLibrary::DeleteDirectoryRecursively(Path);
    }

    /** An entity with a box of Size, whose lowest side has its middle at Location */
    [[nodiscard]] FEntity MakeBox(const FVector& Location, const FVector& Size) const
    {
        const FEntity Entity = World->CreateEntity("Box");
        Entity.AddComponent<CTransformComponent>().Local.Location = Location;
        CBlockoutMeshComponent Mesh;
        Mesh.Solid = FBlockoutBox().Make(Size);
        Entity.AddComponent(Mesh);
        return Entity;
    }

    /** A body at Location with a collider of Shape, 50 cm from its middle to its lowest point */
    [[nodiscard]] FEntity MakeBody(const FVector& Location, ECollider3DShape Shape) const
    {
        const FEntity Entity = World->CreateEntity("Body");
        Entity.AddComponent<CTransformComponent>().Local.Location = Location;
        Entity.AddComponent<CBody3DComponent>();
        CCollider3DComponent Collider;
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
    [[nodiscard]] int32 CountCorners(FEntity Child) const
    {
        return Loader->LoadMeshData(Child.GetComponent<CStaticMeshComponent>().Mesh).GetValue()->Vertices.Num();
    }

public: // Variables
    /** The content folder */
    FString Path;

    /** What the session holds */
    MAssetTypeRegistry Types;
    TUniquePtr<MAssetRegistry> Registry;
    TUniquePtr<MAssetLoader> Loader;
    MSession Session;

    /** The world and its subsystems */
    TUniquePtr<MWorld> World;
    SPhysics3DSubsystem* Physics = nullptr;
    SBlockoutSubsystem* Blockout = nullptr;
};
