#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FRenderTiles.h"
#include "Tiles/Components/CTileLayerComponent.h"
#include "Tiles/Types/FTile.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/TEntityFollower.h"

// Shows the tile layers of a world and makes them solid. Only the chunks that changed are worked on
class STileLayersSubsystem final : public SSubsystem
{
public: // Functions
    /** Constructor */
    STileLayersSubsystem();

    /** Lets go of every layer */
    ~STileLayersSubsystem() override;

    /** Registers the subsystem with Types, which worlds make with their first Tile Layer */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    //~ Begin SSubsystem
    void Initialize(class MSession& Session) override;
    void OnFixedUpdate(class MWorld& World, float FixedDeltaTime) override;
    void OnUpdate(MWorld& World, float DeltaTime) override;
    void OnEditUpdate(MWorld& World, float DeltaTime) override;
    void AddToView(MWorld& World, struct FSceneView& View) const override;
    bool FindBounds(FEntity Entity, FVector& OutMin, FVector& OutMax) const override;
    //~ End SSubsystem

    /** How many chunks the last update worked on; 0 while no layer changes */
    [[nodiscard]] int32 GetTakenCount() const { return TakenCount; }

private: // Types
    /** A chunk of a layer, as it was read last */
    struct FChunk final
    {
        /** What it was read from */
        FTileChunk From;

        /** Its tiles; null for a place without a chunk, which another one may take */
        TSharedPtr<const TArray<uint32>> Cells;

        /** True when its tiles, or those of a chunk beside it, changed since its outline was made */
        bool bChanged = true;
    };

    /** A layer */
    struct FLayer final
    {
        /** Its entity */
        FEntity Entity;

        /** The set that it was made with; unset before the first one */
        TOptional<FAssetId> SetId;

        /** What is solid of the set's tiles */
        TUniquePtr<struct FTileShapes> Shapes;

        /** The size of its cells when its outlines were made, and whether it had some */
        FVector2 CellSize;
        bool bCollides = false;

        /** Its chunks, each at a place that it keeps, and those places by where the chunks are */
        TArray<FChunk> Chunks;
        TDenseMap<uint64, int32> Places;

        /** The places that are free */
        TArray<int32> Free;

        /** What the renderer takes of it. Where it is and how it looks is added for each view */
        FRenderTiles Drawn;
    };

private: // Functions
    /** Brings the layers of World up to date */
    void Follow(MWorld& World);

    /** Reads the set of Layer anew */
    void TakeSet(FLayer& Layer, FAssetId Id);

    /** Reads what changed of the chunks of Layer, and marks those whose outline changes with them */
    void TakeChunks(FLayer& Layer, const CTileLayerComponent& Component);

    /** Makes the outlines of the chunks of Layer that need it, and gives them to its entity */
    void MakeOutlines(FLayer& Layer, const CTileLayerComponent& Component);

    /** Marks the chunk X, Y of Layer, and those around it whose outlines reach what changed: its cells from Min to Max */
    static void MarkAround(FLayer& Layer, int32 X, int32 Y, FTileCell Min, FTileCell Max);

    /** The key of the chunk X, Y in Places */
    [[nodiscard]] static uint64 GetKey(int32 X, int32 Y) { return static_cast<uint64>(static_cast<uint32>(Y)) << 32 | static_cast<uint32>(X); }

private: // Variables
    /** Reads the sets; null when the session has none */
    class SDataLibrarySubsystem* Files = nullptr;

    /** Finds out when files changed */
    const class MAssetRegistry* Assets = nullptr;

    /** Shares the work; null when the session has none */
    class MJobSystem* Jobs = nullptr;

    /** The changes of files that were seen */
    uint64 SeenChanges = 0;

    /** How many chunks the last update worked on */
    int32 TakenCount = 0;

    /** The layers */
    TEntityFollower<FLayer, CTileLayerComponent> Layers;
};
