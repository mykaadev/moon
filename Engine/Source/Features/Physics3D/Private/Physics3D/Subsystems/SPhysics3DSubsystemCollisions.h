#pragma once

#include "Assets/Images/Types/FGrayImage.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"

// The collision of mesh assets and image heights that 3D colliders use, made once per use
class SPhysics3DSubsystem::MCollisions final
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

    /** The collision a mesh asset gives, made once per collider that uses it; it owns its data */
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

        /** One hull around the full mesh's body or part, in meters, for a moving body */
        struct b3HullData* Hull = nullptr;

        /** The full mesh's triangles of the body or part, in meters */
        struct b3MeshData* Triangles = nullptr;

        /** The parts bodies asked for, as bits */
        uint8 Wanted = PiecesPart;

        /** The parts made or tried, as bits, so a mesh that makes none is not tried again */
        uint8 Built = 0;
    };

public: // Functions
    /** A cache with nothing made yet */
    MCollisions(class MJobSystem* InJobs, class MAssetLoader* InLoader);

    /** Readies the collision of Entities' Mesh colliders before their bodies are made */
    void Prepare(TArrayView<const FEntity> Entities);

    /** Makes the collision again of each reloaded mesh and returns the old collisions */
    [[nodiscard]] TArray<TUniquePtr<FAssetCollision>> Reload();

    /** The collision of the mesh and part Key, or null when no collider asked for it */
    [[nodiscard]] FAssetCollision* Find(const FMeshKey& Key);

    /** Makes what Collision lacks: its pieces, then a hull and triangles */
    static void Build(FAssetCollision& Collision);

    /** The mesh whose collision Entity's Mesh collider uses: its own, or the Static Mesh's */
    [[nodiscard]] static FMeshKey GetMeshKey(FEntity Entity, const CCollider3DComponent& Collider);

    /** The heights of the image Id for Entity's collider, held loaded */
    [[nodiscard]] const FGrayImage* LoadHeightMap(FAssetId Id, FEntity Entity);

    /** The heights of the image Id while a height field holds them; null otherwise */
    [[nodiscard]] const FGrayImage* FindHeightMap(FAssetId Id) const;

    /** Stops holding height images that no height field of Live uses */
    void ReleaseHeightMaps(TArrayView<const FBody> Live);

    /** Logs once per asset and part that Key cannot be used for Entity's collider, and Why */
    void Report(FMeshKey Key, FEntity Entity, FStringView Why);

private: // Types
    /** A mesh collision a prepare asks for, with the first entity that asked, to name in a report */
    struct FWanted
    {
        /** The mesh's collision */
        FAssetCollision* Collision = nullptr;

        /** The first entity that asked for it */
        FEntity Entity;
    };

private: // Functions
    /** The mesh collisions the Mesh colliders of Entities ask for and lack, each once */
    [[nodiscard]] TArray<FWanted> FindWanted(TArrayView<const FEntity> Entities);

    /** Reads the meshes of Wanted not yet read, on the loader's workers; reports failures */
    [[nodiscard]] TArray<FAssetCollision*> LoadMeshes(TArrayView<const FWanted> Wanted);

    /** Makes what each of Built lacks, each on a worker, and returns once all are made */
    void BuildAll(TArrayView<FAssetCollision* const> Built);

    /** Makes Collision's pieces from its collision nodes */
    static void MakePieces(FAssetCollision& Collision);

    /** True when the points of Source fit a ball or capsule in OutPiece */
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

    /** The assets and parts that could not be used, each reported once */
    TArray<FMeshKey> FailedAssets;

    /** How many meshes the loader had read at the last look for new copies */
    uint32 SeenMeshReads = 0;
};
