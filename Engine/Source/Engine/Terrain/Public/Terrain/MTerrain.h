#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Images/Data/FGrayImage.h"
#include "Jobs/JobsTypes.h"
#include "Meshes/Data/FMeshData.h"
#include "Threading/TAtomic.h"
#include "World/MEntity.h"
#include "World/MSubsystem.h"

// Makes the ground each Terrain describes, as generated children that are never saved: one per
// chunk, with a Static Mesh built on the workers, and one that collides as a height field with
// the terrain's holes, made at once so bodies stand on it from the first step. Each piece of data
// gets an id worked out from what it was made from, so a second world with the same terrain
// reuses it, and a change gives a new id that nothing can mistake for the old data. Each world
// holds the ids it uses in the loader, and the data goes when the last one lets go
//
//     MTerrain::RegisterComponents(Types);                       // the module does these at startup
//     MTerrain::RegisterSubsystem(Types, Jobs, &Assets.GetLoader(), Debug);
//
// A game makes the ground once, as it starts. An editor makes it again whenever a terrain, or a
// Hole area under it, changes; the old chunks draw until the new ones are built
class MTerrain final : public MSubsystem
{
public: // Functions
    /** Registers the terrain's and the areas' components with Types, so scenes save them and Details edits them */
    static void RegisterComponents(class MComponentRegistry& Types);

    /**
     * Registers the subsystem that worlds with a terrain make, in games and editors: it builds on InJobs,
     * or at once when null, and keeps its data in InLoader; adds the areas overlay to InDebug when given
     */
    static void RegisterSubsystem(class MComponentRegistry& Types, class MJobSystem* InJobs, class MAssetLoader* InLoader,
        class MDebugDraw* InDebug);

    /** A subsystem that builds on InJobs, or at once when null, and keeps the data it makes in InLoader */
    MTerrain(class MJobSystem* InJobs, class MAssetLoader* InLoader);

    /** Waits for the builds still running, and lets go of the data every terrain holds */
    ~MTerrain() override;

    //~ Begin MSubsystem
    void OnStart(class MWorld& World) override;
    void OnUpdate(class MWorld& World, float DeltaTime) override;
    void OnEditUpdate(class MWorld& World, float DeltaTime) override;
    /** Adds the outlines of the areas over each terrain, on its ground, when Debug shows the areas overlay */
    void AddDebugShapes(const class MDebugDraw& Debug, TArray<struct FDebugShape>& Out) const override;
    //~ End MSubsystem

    /**
     * The heights Terrain's ground was last made from, with its holes, or null before it is made; a new
     * image whenever they change, so one kept can be compared by address
     */
    [[nodiscard]] TSharedPtr<const FGrayImage> FindGround(MEntity Terrain) const;

public: // Variables
    /** The Key of a terrain's generated child that collides; its chunks' Keys are their numbers, row after row */
    static constexpr uint64 ColliderKey = ~uint64{0};

    /** The overlay that outlines the areas: Clear areas with their falloff, and holes */
    static constexpr FStringView AreasCategory = "areas";

private:
    // What the workers build for one terrain, and when they finished
    struct FBuild final
    {
        /** The heights the chunks are made from, with their holes */
        TSharedPtr<const FGrayImage> Heights;

        /** The terrain's size and heights, and the cells along a chunk's side */
        FVector2 Size{};
        FVector2 HeightRange{};
        int32 ChunkQuads = 0;

        /** How many chunks lie along a row */
        int32 ChunksAcross = 0;

        /** The material every chunk draws with */
        FMeshMaterial Material{};

        /** The chunks to build, by number, and what each became */
        TArray<int32> Chunks;
        TArray<FMeshData> Meshes;

        /** The chunks not built yet; the worker that builds the last one sets Ended */
        TAtomic<int32> Left = 0;

        /** When the build started, and when its last chunk was done, on the trace clock */
        uint64 Started = 0;
        uint64 Ended = 0;
    };

    // One terrain and what was made for it
    struct FMade final
    {
        /** The terrain's entity */
        MEntity Terrain;

        /** A hash of everything the ground was made from; 0 before it is made */
        uint64 Inputs = 0;

        /** The terrain's height image, and the hash of its pixels */
        TSharedPtr<const FGrayImage> Heights{};
        uint64 PixelHash = 0;

        /** The heights with the holes cut into them, which the ground is made from: Heights itself without holes */
        TSharedPtr<const FGrayImage> Ground{};

        /** The mesh of each chunk, by number, once its children show it; held in the loader */
        TArray<FAssetId> Chunks{};

        /** What each chunk's mesh will be once the running build is done; held in the loader */
        TArray<FAssetId> Wanted{};

        /** The id of Ground when it has holes; held in the loader */
        FAssetId Collider{};

        /** The running build, and what it fills in */
        FJobHandle Job{};
        TSharedPtr<FBuild> Build{};

        /** The last problem logged, so it is logged once */
        FString Problem{};
    };

    /** Makes the ground again for each terrain of World whose inputs changed, and lets go of what went away; one still building waits */
    void Refresh(class MWorld& World);

    /** Loads the heights of Made's terrain and hashes their pixels when they are new; false, and logged once, when they cannot load */
    [[nodiscard]] bool LoadHeights(FMade& Made);

    /** Makes Made's ground with the holes of HoleAreas, its collider at once and its chunks; Shape is the hash of its heights and settings */
    void Make(FMade& Made, uint64 Inputs, uint64 Shape, TArrayView<const struct FAreaCapsule> HoleAreas);

    /** Cuts the holes of HoleAreas into Made's ground, reusing OldGround when they are the same, and points its collider child at it */
    void MakeGround(FMade& Made, uint64 Shape, const TSharedPtr<const FGrayImage>& OldGround, TArrayView<const struct FAreaCapsule> HoleAreas);

    /** Names each chunk of Made's ground by what it is made from, then shows them, or starts building the ones not made yet */
    void MakeChunks(FMade& Made, uint64 Shape);

    /** Builds the chunks of Build on the workers, or at once without them */
    void StartBuild(FMade& Made, TSharedPtr<FBuild> Build);

    /** Shows the built chunks of each finished build */
    void FinishBuilds();

    /** Points Made's chunk children at Wanted: changed ones in place, new ones made, extra ones destroyed; lets go of unused meshes */
    void ShowChunks(FMade& Made);

    /** Makes Held the ids Ids, holding them in the loader and letting go of the ones held before */
    void Hold(TArray<FAssetId>& Held, TArray<FAssetId> Ids);

    /** Lets go of every id Made holds in the loader */
    void ReleaseAll(FMade& Made);

    /** Logs Problem for Made, once while it stays the same */
    static void Report(FMade& Made, FString Problem);

    /** Gives Material the layers, layer weights and color map of Terrain */
    static void ApplyMaterial(struct FMeshMaterial& Material, const struct FTerrainComponent& Terrain);

    /** A hash of what gives Terrain's ground its shape: its size, heights and chunks, and its image of PixelHash */
    [[nodiscard]] static uint64 GetShapeHash(const struct FTerrainComponent& Terrain, const FGrayImage& Heights, uint64 PixelHash);

    /** A hash of everything Terrain's ground is made from: its Shape, friction, material and HoleAreas; never 0 */
    [[nodiscard]] static uint64 GetInputsHash(const struct FTerrainComponent& Terrain, uint64 Shape, TArrayView<const struct FAreaCapsule> HoleAreas);

    /** A hash of what Terrain's material is made from */
    [[nodiscard]] static uint64 GetMaterialHash(const struct FTerrainComponent& Terrain);

    /** An asset id worked out from Hash, never the empty id */
    [[nodiscard]] static FAssetId MakeId(uint64 Hash);

    /** ChunkQuads as the power of two from 4 to 256 at or below it */
    [[nodiscard]] static int32 GetChunkQuads(int32 ChunkQuads);

private: // Variables
    /** The change list of terrains and areas, so a game makes the ground of ones added or changed after it starts */
    int32 Watched = IndexNone;

    /** Runs the builds, or null to build at once; the application owns it */
    class MJobSystem* Jobs = nullptr;

    /** Keeps what is made; the application owns it */
    class MAssetLoader* Loader = nullptr;

    /** The terrains seen, with what was made for them */
    TArray<FMade> Terrains;
};
