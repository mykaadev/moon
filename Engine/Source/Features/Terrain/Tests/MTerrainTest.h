#pragma once

#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "Terrain/Libraries/LTerrainBrushesLibrary.h"
#include "Terrain/Libraries/LTerrainSurfaceLibrary.h"
#include "Terrain/Subsystems/STerrainSculptsSubsystem.h"
#include "Terrain/Subsystems/STerrainSubsystem.h"
#include "Terrain/Types/FTerrainAssetTypes.h"
#include "World/Components/CTransformComponent.h"
#include "World/Libraries/LGeneratedChildrenLibrary.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"

#include <doctest/doctest.h>

// A session with sculpts over an empty content folder, and a world with terrain and physics
class MTerrainTest final
{
public: // Functions
    /** Makes the folder, the session and a world of Type */
    explicit MTerrainTest(EWorldType Type = EWorldType::Game)
        : Path(LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid())))
    {
        REQUIRE(LFileSystemLibrary::CreateDirectories(Path).IsOk());
        FAssetsAssetTypes::Register(Types);
        FTerrainAssetTypes::Register(Types);
        Registry = MAssetRegistry::Create(Path, Types).StealValue();
        Loader = MakeUnique<MAssetLoader>(*Registry, nullptr);
        Session.Seed(*Registry);
        Session.Seed(*Loader);
        Sculpts = &Session.AddSubsystem<STerrainSculptsSubsystem>(EFramePhase::BeginFrame);
        Session.Start();
        World = MWorld::Create(nullptr, Type, &Session);
        Physics = &World->AddSubsystem<SPhysics3DSubsystem>(ETickGroup::Physics);
        Terrains = &World->AddSubsystem<STerrainSubsystem>(ETickGroup::PrePhysics);
    }

    /** Deletes the folder */
    ~MTerrainTest()
    {
        World.Reset();
        Session.Stop();
        (void)LFileSystemLibrary::DeleteDirectoryRecursively(Path);
    }

    /** A flat terrain 64 m a side, with 129 samples a side in 16 chunks of 32 squares */
    [[nodiscard]] FEntity MakeTerrain() const
    {
        const FEntity Entity = World->CreateEntity("Ground");
        Entity.AddComponent<CTransformComponent>();
        CTerrainComponent Terrain;
        Terrain.Size = FVector2(6400.0f, 6400.0f);
        Terrain.Resolution = 129;
        Terrain.ChunkQuads = 32;
        Entity.AddComponent(Terrain);
        return Entity;
    }

    /** Flat ground as large as MakeTerrain's, with 65 samples a side */
    [[nodiscard]] static FTerrainGround MakeGround()
    {
        FTerrainGround Ground;
        Ground.Size = FVector2(6400.0f, 6400.0f);
        LTerrainSurfaceLibrary::SetGrid(Ground, 65);
        return Ground;
    }

    /** Works Brush on Ground at Center for Time seconds */
    static void Sculpt(FTerrainGround& Ground, const FTerrainBrush& Brush, const FVector& Center, float Time = 1.0f)
    {
        FTerrainStamp Stamp;
        Stamp.Center = Center;
        Stamp.Time = Time;
        LTerrainBrushesLibrary::ApplyLine(Ground, Brush, Center, Stamp);
    }

    /** Takes Steps fixed steps, each in a frame of its own */
    void Step(int32 Steps = 1) const
    {
        for (int32 Index = 0; Index < Steps; ++Index)
        {
            World->FixedUpdate(1.0f / 60.0f);
            World->Update(1.0f / 60.0f);
        }
    }

public: // Variables
    /** The content folder */
    FString Path;

    /** What the session holds */
    MAssetTypeRegistry Types;
    TUniquePtr<MAssetRegistry> Registry;
    TUniquePtr<MAssetLoader> Loader;
    MSession Session;
    STerrainSculptsSubsystem* Sculpts = nullptr;

    /** The world and its subsystems */
    TUniquePtr<MWorld> World;
    SPhysics3DSubsystem* Physics = nullptr;
    STerrainSubsystem* Terrains = nullptr;
};
