#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FGrayImage.h"
#include "Meshes/Data/FMeshData.h"
#include "Physics3D/MPhysics3D.h"

// The collision of the mesh assets and the heights of the images that 3D colliders use, made
// once for every collider that uses them and kept while the physics lives. A mesh's collision is
// made on the job system's workers, and made again when the loader reads a new copy of the mesh
//
//     Collisions.Prepare(Changed);                 // before the bodies of Changed are made
//     MCollisions::FAssetCollision* Made = Collisions.Find(Body.MeshKey);
class MPhysics3D::MCollisions final
{
public: // Types
    /** A piece of the collision that a mesh's art gives, in the mesh's space */
    struct FPiece
    {
        /** The convex hull, in meters; null for a ball or a capsule. Owned by the collision it belongs to */
        struct b3HullData* Hull = nullptr;

        /** The centers of a capsule's two ends, in centimeters; the same point for a ball */
        FVector Start;
        FVector End;

        /** The radius of a ball or a capsule, in centimeters */
        float Radius = 0.0f;
    };

    /** The collision a mesh asset gives, made once for every collider that uses the mesh; it owns its hulls and triangles */
    struct FAssetCollision
    {
        /** The parts, as bits of Wanted and Built */
        static constexpr uint8 PiecesPart = 1;
        static constexpr uint8 HullPart = 2;
        static constexpr uint8 TrianglesPart = 4;

        /** The value of Part when the mesh has no part of the key's name */
        static constexpr int32 MissingPart = -2;

        FAssetCollision() = default;
        FAssetCollision(const FAssetCollision&) = delete;
        FAssetCollision& operator=(const FAssetCollision&) = delete;

        /** Destroys the hulls and triangles */
        ~FAssetCollision();

        /** True when it lacks a part that bodies asked for */
        [[nodiscard]] bool NeedsBuild() const { return (Wanted & ~Built) != 0; }

        /** The mesh asset and the part */
        FMeshKey Key;

        /** The part among the mesh's, -1 for the body, or MissingPart; set when it is built */
        int32 Part = -1;

        /** The copy of the mesh it was made from, held so it stays loaded */
        TSharedPtr<const FMeshData> Mesh;

        /** The pieces the art gives, from its collision nodes; empty when it gives none */
        TArray<FPiece> Pieces;

        /** One hull around the full mesh's body or part, in meters, for a body that moves when the art gives no pieces */
        struct b3HullData* Hull = nullptr;

        /** The full mesh's triangles of the body or part, in meters, for a static body when the art gives no pieces */
        struct b3MeshData* Triangles = nullptr;

        /** The parts bodies asked for, as bits: the pieces always, the hull and the triangles once a body needs them */
        uint8 Wanted = PiecesPart;

        /** The parts made or tried, as bits, so a mesh that makes none is not tried again */
        uint8 Built = 0;
    };

public: // Functions
    /** A cache with nothing made yet; Jobs, when set, makes collisions side by side; Loader reads the assets */
    MCollisions(class MJobSystem* InJobs, class MAssetLoader* InLoader);

    /**
     * Readies the collision of the Mesh colliders of Entities before their bodies are made: reads
     * the meshes not read yet, all at once, and makes their pieces, hulls and triangles on the
     * job system's workers, waiting once
     */
    void Prepare(TArrayView<const MEntity> Entities);

    /**
     * Makes the collision again of each mesh the loader has a new copy of, and returns the old
     * collisions, which the bodies that use them need until their shapes are made again. Looks
     * only when the loader read a mesh since the last look
     */
    [[nodiscard]] TArray<TUniquePtr<FAssetCollision>> Reload();

    /** The collision of the mesh and part Key, or null when no collider asked for it */
    [[nodiscard]] FAssetCollision* Find(const FMeshKey& Key);

    /** Makes what Collision lacks: its pieces, then, when the art gives none, the hull and the triangles that bodies asked for. Safe on any thread for different collisions */
    static void Build(FAssetCollision& Collision);

    /** The mesh whose collision Entity's Mesh collider uses: its own Mesh, or else the entity's Static Mesh; with the part the Static Mesh draws when it is the same mesh */
    [[nodiscard]] static FMeshKey GetMeshKey(MEntity Entity, const FCollider3DComponent& Collider);

    /** The heights of the image Id for Entity's collider, held so they stay loaded; null, and reported, when it cannot be read */
    [[nodiscard]] const FGrayImage* LoadHeightMap(FAssetId Id, MEntity Entity);

    /** The heights of the image Id while a height field holds them; null otherwise */
    [[nodiscard]] const FGrayImage* FindHeightMap(FAssetId Id) const;

    /** Stops holding the height images that no height field of Bodies uses, so images made in code for a while are freed */
    void ReleaseHeightMaps(TArrayView<const FBody> Bodies);

    /** Logs that the asset or part Key cannot be used for Entity's collider, and Why, a full sentence; once for each asset and part until a new copy arrives */
    void Report(FMeshKey Key, MEntity Entity, FStringView Why);

private: // Types
    /** A mesh collision a prepare asks for, with the first entity that asked, to name in a report */
    struct FWanted
    {
        /** The mesh's collision */
        FAssetCollision* Collision = nullptr;

        /** The first entity that asked for it */
        MEntity Entity;
    };

private: // Functions
    /** The mesh collisions the Mesh colliders of Entities ask for and lack, each once */
    [[nodiscard]] TArray<FWanted> FindWanted(TArrayView<const MEntity> Entities);

    /** Reads the meshes of Wanted not read yet, side by side on the loader's workers; reports and forgets those that cannot be read */
    [[nodiscard]] TArray<FAssetCollision*> LoadMeshes(TArrayView<const FWanted> Wanted);

    /** Makes what each of Built lacks, each on a worker, and returns once all are made */
    void BuildAll(TArrayView<FAssetCollision* const> Built);

    /** Makes Collision's pieces from its body's or part's collision nodes, each placed by its node in the body's or part's space; logs the pieces that cannot be what they say */
    static void MakePieces(FAssetCollision& Collision);

    /** True when the points of the ball or capsule piece Source fit one, in OutPiece placed by Node; a piece that strays is its hull instead */
    [[nodiscard]] static bool FitRoundPiece(const FMeshCollision& Source, const FTransform& Node, FPiece& OutPiece);

private: // Variables
    /** The job system that makes collisions side by side, or null to make them on the calling thread */
    class MJobSystem* Jobs = nullptr;

    /** Reads the meshes and images of colliders, or null; the application owns it */
    class MAssetLoader* Loader = nullptr;

    /** The collision of the meshes that colliders use, by asset and part */
    TMap<FMeshKey, TUniquePtr<FAssetCollision>> Collisions;

    /** The heights of the images that height fields use, by asset, held so they stay loaded */
    TMap<FAssetId, TSharedPtr<const FGrayImage>> HeightMaps;

    /** The assets and parts that could not be used, each reported once until a new copy of the asset arrives */
    TArray<FMeshKey> FailedAssets;

    /** How many meshes the loader had read at the last look for new copies */
    uint32 SeenMeshReads = 0;
};
