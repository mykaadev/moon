#pragma once

#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Components/Data/Components.h"
#include "Components/Library/FGeneratedChildren.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Physics3D/MPhysics3D.h"
#include "Terrain/Components/TerrainComponents.h"
#include "Terrain/FTerrainAssetTypes.h"
#include "Terrain/Library/FTerrainBrushes.h"
#include "Terrain/Library/FTerrainSurface.h"
#include "Terrain/MTerrain.h"
#include "Terrain/MTerrainSculpts.h"
#include "World/MSession.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// A session with sculpts over an empty content folder, and a world with terrain and physics
class MTerrainTest final
{
public: // Functions
    /** Makes the folder, the session and a world of Type */
    explicit MTerrainTest(EWorldType Type = EWorldType::Game)
        : Path(FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid())))
    {
        REQUIRE(FFileSystem::CreateDirectories(Path).IsOk());
        FAssetsAssetTypes::Register(Types);
        FTerrainAssetTypes::Register(Types);
        Registry = MAssetRegistry::Create(Path, Types).StealValue();
        Loader = MakeUnique<MAssetLoader>(*Registry, nullptr);
        Session.Seed(*Registry);
        Session.Seed(*Loader);
        Sculpts = &Session.AddSubsystem<MTerrainSculpts>(EFramePhase::BeginFrame);
        Session.Start();
        World = MWorld::Create(nullptr, Type, &Session);
        Physics = &World->AddSubsystem<MPhysics3D>(ETickGroup::Physics);
        Terrains = &World->AddSubsystem<MTerrain>(ETickGroup::PrePhysics);
    }

    /** Deletes the folder */
    ~MTerrainTest()
    {
        World.Reset();
        Session.Stop();
        (void)FFileSystem::DeleteDirectoryRecursively(Path);
    }

    /** A flat terrain 64 m a side, with 129 samples a side in 16 chunks of 32 squares */
    [[nodiscard]] MEntity MakeTerrain() const
    {
        const MEntity Entity = World->CreateEntity("Ground");
        Entity.AddComponent<FTransformComponent>();
        FTerrainComponent Terrain;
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
        FTerrainSurface::SetGrid(Ground, 65);
        return Ground;
    }

    /** Works Brush on Ground at Center for Time seconds */
    static void Sculpt(FTerrainGround& Ground, const FTerrainBrush& Brush, const FVector& Center, float Time = 1.0f)
    {
        FTerrainStamp Stamp;
        Stamp.Center = Center;
        Stamp.Time = Time;
        FTerrainBrushes::ApplyLine(Ground, Brush, Center, Stamp);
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
    MAssetTypes Types;
    TUniquePtr<MAssetRegistry> Registry;
    TUniquePtr<MAssetLoader> Loader;
    MSession Session;
    MTerrainSculpts* Sculpts = nullptr;

    /** The world and its subsystems */
    TUniquePtr<MWorld> World;
    MPhysics3D* Physics = nullptr;
    MTerrain* Terrains = nullptr;
};
