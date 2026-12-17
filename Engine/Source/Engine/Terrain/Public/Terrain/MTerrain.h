#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Images/Data/FGrayImage.h"
#include "Jobs/JobsTypes.h"
#include "Meshes/Data/FMeshData.h"
#include "Threading/TAtomic.h"
#include "World/MEntity.h"
#include "World/MSubsystem.h"

// Makes each Terrain's generated, unsaved ground
class MTerrain final : public MSubsystem
{
public: // Functions
    /** Registers the terrain's and the areas' components with Types */
    static void RegisterComponents(class MComponentRegistry& Types);

    /** Registers the subsystem that worlds with a terrain make, in games and editors */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** A subsystem with no terrains yet */
    MTerrain() = default;

    /** Builds on the session's jobs, or at once without them */
    void Initialize(class MSession& Session) override;

    /** Waits for the builds still running, and lets go of the data every terrain holds */
    ~MTerrain() override;

    void OnStart(class MWorld& World) override;
    void OnUpdate(class MWorld& World, float DeltaTime) override;
    void OnEditUpdate(class MWorld& World, float DeltaTime) override;
    void AddDebugShapes(class MWorld& World, const class MDebugDraw& Debug, float Alpha, TArray<struct FDebugShape>& Out) const override;

    /** True while the workers still build the chunks of a terrain */
    [[nodiscard]] bool IsLoading() const override;

public: // Variables
    /** The Key of a terrain's generated child that collides */
    static constexpr uint64 ColliderKey = ~uint64{0};

private: // Types
    /** What the workers build for one terrain, and when they finished */
    struct FBuild final
    {
        /** The heights the chunks are made from, with their holes */
        TSharedPtr<const FGrayImage> Heights;

        /** The terrain's size and heights, and the cells along a chunk's side */
        FVector2 Size;
        FVector2 HeightRange;
        int32 ChunkQuads = 0;

        /** How many chunks lie along a row */
        int32 ChunksAcross = 0;

        /** The material every chunk draws with */
        FMeshMaterial Material;

        /** The chunks to build, by number, and what each became */
        TArray<int32> Chunks;
        TArray<FMeshData> Meshes;

        /** The chunks not built yet; the worker that builds the last one sets Ended */
        TAtomic<int32> Left = 0;

        /** When the build started, and when its last chunk was done, on the trace clock */
        uint64 Started = 0;
        uint64 Ended = 0;
    };

    /** One terrain and what was made for it */
    struct FMade final
    {
        /** The terrain's entity */
        MEntity Terrain;

        /** A hash of everything the ground was made from; 0 before it is made */
        uint64 Inputs = 0;

        /** The terrain's height image, and the hash of its pixels */
        TSharedPtr<const FGrayImage> Heights;
        uint64 PixelHash = 0;

        /** The heights with the holes cut into them, which the ground is made from */
        TSharedPtr<const FGrayImage> Ground;

        /** The mesh of each chunk, by number, once its children show it; held in the loader */
        TArray<FAssetId> Chunks;

        /** What each chunk's mesh will be once the running build is done; held in the loader */
        TArray<FAssetId> Wanted;

        /** The id of Ground when it has holes; held in the loader */
        FAssetId Collider;

        /** The running build, and what it fills in */
        FJobHandle Job;
        TSharedPtr<FBuild> Build;

        /** The material its Surface was read from */
        FAssetId Material;

        /** The terrain's material with its layers, which every chunk draws with */
        FMeshMaterial Surface;

        /** The images of that material, which a terrain without layers shows; unset for none */
        TOptional<FMaterialLayer> Images;

        /** The last problem logged, so it is logged once */
        FString Problem;
    };

private: // Functions
    /** Remakes the ground of each World terrain whose inputs changed and releases what went away */
    void Refresh(class MWorld& World);

    /** Loads Made's heights and hashes their pixels when new */
    [[nodiscard]] bool LoadHeights(FMade& Made);

    /** Makes Made's Surface from its material and layers */
    void UpdateSurface(FMade& Made, bool bReload) const;

    /** Moves the images of the material that Made's Surface holds into its Images */
    static void TakeImages(FMade& Made);

    /** Makes Made's ground, collider and chunks with HoleAreas holes */
    void Make(FMade& Made, uint64 Inputs, uint64 Shape, TArrayView<const struct FAreaCapsule> HoleAreas);

    /** Cuts HoleAreas holes into Made's ground, reusing OldGround when equal */
    void MakeGround(FMade& Made, uint64 Shape, const TSharedPtr<const FGrayImage>& OldGround,
        TArrayView<const struct FAreaCapsule> HoleAreas);

    /** Names each chunk of Made's ground by its inputs */
    void MakeChunks(FMade& Made, uint64 Shape);

    /** Builds the chunks of Build on the workers, or at once without them */
    void StartBuild(FMade& Made, TSharedPtr<FBuild> Build);

    /** Shows the built chunks of each finished build */
    void FinishBuilds();

    /** Points Made's chunk children at Wanted: updates, adds and destroys them */
    void ShowChunks(FMade& Made);

    /** Makes Held the ids Ids, holding them in the loader and letting go of the ones held before */
    void Hold(TArray<FAssetId>& Held, TArray<FAssetId> Ids);

    /** Lets go of every id Made holds in the loader */
    void ReleaseAll(FMade& Made);

    /** A hash of what gives Terrain's ground its shape */
    [[nodiscard]] static uint64 GetShapeHash(
        const struct FTerrainComponent& Terrain, const FGrayImage& Heights, uint64 PixelHash);

    /** A hash of everything Terrain's ground is made from; never 0 */
    [[nodiscard]] static uint64 GetInputsHash(const struct FTerrainComponent& Terrain, uint64 Shape,
        const FMeshMaterial& Surface, TArrayView<const struct FAreaCapsule> HoleAreas);

    /** A hash of what sets Surface apart from the surfaces of other terrains */
    [[nodiscard]] static uint64 GetSurfaceHash(const FMeshMaterial& Surface);

private: // Variables
    /** The change list of terrains and areas, so a game builds ground added later */
    int32 Changes = IndexNone;

    /** Runs the builds, or null to build at once; the application owns it */
    class MJobSystem* Jobs = nullptr;

    /** Finds the files of the materials; the application owns it */
    class MAssetRegistry* Registry = nullptr;

    /** Keeps what is made; the application owns it */
    class MAssetLoader* Loader = nullptr;

    /** The terrains seen, with what was made for them */
    TArray<FMade> Terrains;
};
