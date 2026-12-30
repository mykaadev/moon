#pragma once

#include "Assets/Images/Types/FGrayImage.h"
#include "Assets/Meshes/Types/MeshesTypes.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "MeshPartition/Partition/Objects/MMeshPartition.h"
#include "MeshPartition/Partition/Objects/MPieceChildren.h"
#include "Terrain/Objects/MTerrainModifiers.h"
#include "Terrain/Objects/MTerrainRefiner.h"
#include "Terrain/Subsystems/STerrainSculptsSubsystem.h"
#include "Terrain/Types/FTerrainGround.h"
#include "Terrain/Types/TerrainTypes.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/FEntity.h"
#include "World/Types/TEntityFollower.h"

// Makes each Terrain's generated, unsaved ground: chunks that are each built on their own, and what bodies stand on
class STerrainSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the subsystem that worlds with a terrain make, in games and editors */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** A subsystem with no terrains yet */
    STerrainSubsystem() = default;

    /** Builds on the session's jobs, or at once without them */
    void Initialize(class MSession& Session) override;

    /** Waits for the builds still running, and lets go of the data every terrain holds */
    ~STerrainSubsystem() override;

    void OnStart(class MWorld& World) override;
    void OnUpdate(class MWorld& World, float DeltaTime) override;
    void OnEditUpdate(class MWorld& World, float DeltaTime) override;
    void AddDebugShapes(class MWorld& World, const class SDebugDrawSubsystem& Debug, float Alpha, TArray<struct FDebugShape>& Out) const override;

    /** The box around the lines of a modifier or a volume, such as a cave; the ground has meshes, which have boxes */
    bool FindBounds(FEntity Entity, FVector& OutMin, FVector& OutMax) const override;

    /** True while the workers still build the chunks of a terrain */
    [[nodiscard]] bool IsLoading() const override;

    /** The ground of Terrain as it was last made, with its modifiers and holes; null before that. To change it, start
     * from STerrainSculptsSubsystem::GetGround, which leaves the modifiers out */
    [[nodiscard]] TSharedPtr<const FTerrainGround> FindGround(FEntity Terrain) const;

    /** The height of Terrain at Point, in its space and seen from above, as if Ignored were no modifier; unset without
     * ground. Caves and arches do not count: cast a ray to stand in or on one */
    [[nodiscard]] TOptional<float> FindHeight(FEntity Terrain, FVector2 Point, FEntity Ignored) const;

    /** How many chunks of Terrain were built so far, to see how little a change costs */
    [[nodiscard]] int32 GetBuildCount(FEntity Terrain) const;

public: // Variables
    /** The Key of a terrain's generated child that collides as a height field */
    static constexpr uint64 ColliderKey = ~uint64{0};

private: // Types
    /** One terrain and what was made for it */
    struct FMade final
    {
        /** The terrain's entity */
        FEntity Entity;

        /** A hash of everything the ground was made from; 0 before it is made */
        uint64 Inputs = 0;

        /** A hash of what places the chunks; a new one replaces them all together */
        uint64 Layout = 0;

        /** The squares along a chunk's side, and the chunks along a row and a column of the grid */
        int32 ChunkQuads = 0;
        int32 Across = 0;
        int32 Down = 0;

        /** The ground the chunks are made from */
        TSharedPtr<const FTerrainGround> Ground;

        /** What gives it more points than its heights have, and the ground with those, before the modifiers */
        TUniquePtr<MTerrainRefiner> Refiner;
        TSharedPtr<const FTerrainGround> Refined;

        /** The modifiers under it, whose result is the ground's sculpt */
        TUniquePtr<MTerrainModifiers> Modifiers;

        /** The hash of the height image's pixels, and the image it belongs to */
        uint64 PixelHash = 0;
        TSharedPtr<const FGrayImage> Hashed;

        /** The hash of what the sculpt moves, 0 for nothing, and the sculpt it belongs to */
        uint64 SculptKey = 0;
        TSharedPtr<const FTerrainSculpt> Keyed;

        /** The hash of what is painted; 0 for nothing */
        uint64 PaintKey = 0;

        /** The areas that cut holes, as they were when the ground was last looked at */
        TArray<FAreaCapsule> HoleAreas;

        /** The holes and what they were made from, and a hash of those in each chunk */
        uint64 HolesKey = 0;
        TSharedPtr<const TArray<uint8>> Holes;
        TArray<uint64> ChunkHoles;

        /** The chunks that show; with another Layout, all together once they are built */
        TUniquePtr<MPieceChildren> Chunks;

        /** What bodies stand on in each chunk; null when the height image is enough */
        TUniquePtr<MMeshPartition> Collision;

        /** True while the height image collides, also while the chunks that will take its place are built */
        bool bField = false;

        /** The id of the height image with holes that collides; held in the loader */
        FAssetId Collider;

        /** The sculpt that it holds */
        FAssetId Sculpt;

        /** The material its Surface was read from */
        FAssetId Material;

        /** True when it is made of a graph */
        bool bGraph = false;

        /** That material when it is made of a graph and there are no layers: the chunks draw with it as any mesh does; else empty */
        FAssetId GraphMaterial;

        /** The terrain's material with its layers, which every chunk draws with */
        FMeshMaterial Surface;

        /** The images of what is painted on it; null without layers */
        TSharedPtr<FTerrainPaintImages> Paint;

        /** The images of that material, which a terrain without layers shows; unset for none */
        TOptional<FMaterialLayer> Images;

        /** The last problem logged, so it is logged once */
        FString Problem;
    };

private: // Functions
    /** Takes in the terrains that came to World and lets go of those that went. True when one, or what may shape it, changed */
    bool FollowTerrains(class MWorld& World);

    /** Remakes the ground of each terrain whose inputs changed */
    void Refresh(class MWorld& World);

    /** Remakes Made's ground when its inputs changed */
    void RefreshTerrain(class MWorld& World, FMade& Made, bool bReload);

    /** Finds Made's ground, without its holes; false, with the reason in the log, when there is none */
    [[nodiscard]] bool ReadGround(FMade& Made, FTerrainGround& Ground);

    /** True when a modifier or a hole of a terrain changed or moved since the ground was made */
    [[nodiscard]] bool HaveModifiersChanged();

    /** True when a material changed since the terrains were last made */
    [[nodiscard]] bool HaveMaterialsChanged() const;

    /** Makes Made's Surface from its material and layers */
    void UpdateSurface(FMade& Made, const FTerrainGround& Ground, bool bReload) const;

    /** Moves the images of the material that Made's Surface holds into its Images */
    static void TakeImages(FMade& Made);

    /** Cuts the holes of Made's HoleAreas into Ground, unless they are the ones it had */
    static void CutHoles(FMade& Made, FTerrainGround& Ground);

    /** Names the chunks to draw by what they are made from, and has the ones that changed built */
    void SetChunks(FMade& Made);

    /** Makes what bodies stand on: the height image where it is the whole ground, else a mesh for each chunk */
    void SetCollision(class MWorld& World, FMade& Made);

    /** Makes Made's child that collides as a height field, or destroys it when Heights is empty */
    void SetHeightField(FMade& Made, FAssetId Heights);

    /** Lets the chunks of Made collide instead of the height field */
    void UseChunkColliders(FMade& Made);

    /** Gives Made's child for chunk Chunk the shape that was built for it to collide with */
    static void SetChunkCollider(FMade& Made, int32 Chunk);

    /** Takes the chunks that were built, and shows them */
    void FinishBuilds();

    /** What the chunks of Made draw with: its ground, then each surface that the walls of its caves show. Sets a hash */
    [[nodiscard]] static TArray<FMeshMaterial> MakeMaterials(const FMade& Made, uint64& OutKey);

    /** The pieces of Made's partitions, one for each chunk, with keys that continue Seed */
    [[nodiscard]] static TArray<FMeshPiece> MakePieces(const FMade& Made, uint64 Seed);

    /** Tells Made's chunks which camera of World looks at them */
    static void SetViews(class MWorld& World, FMade& Made);

    /** Lets go of everything Made holds */
    void ReleaseAll(FMade& Made);

    /** A hash of what gives chunk Chunk of Made its shape, continuing Seed */
    [[nodiscard]] static uint64 GetChunkKey(const FMade& Made, uint64 Seed, int32 Chunk);

    /** A hash of what sets Surface apart from the surfaces of other terrains */
    [[nodiscard]] static uint64 GetSurfaceHash(const FMeshMaterial& Surface);

private: // Variables
    /** Runs the builds, or null to build at once; the application owns it */
    class MJobSystem* Jobs = nullptr;

    /** Finds the files of the materials; the application owns it */
    class MAssetRegistry* Registry = nullptr;

    /** Keeps what is made; the application owns it */
    class MAssetLoader* Loader = nullptr;

    /** Holds the sculpts: the session's, or OwnSculpts */
    STerrainSculptsSubsystem* Sculpts = nullptr;

    /** Holds the sculpts in a session that has no subsystem for them */
    TUniquePtr<STerrainSculptsSubsystem> OwnSculpts;

    /** The change of the sculpts that the terrains were last made from */
    uint64 SeenSculpts = 0;

    /** The change of the assets that the terrains were last made after */
    uint64 SeenAssets = 0;

    /** The terrains, with what was made for them */
    TEntityFollower<FMade, struct CTerrainComponent, struct CAreaComponent, struct CTerrainModifierComponent, struct CTerrainVolumeComponent, struct CSplineComponent> Terrains;
};
