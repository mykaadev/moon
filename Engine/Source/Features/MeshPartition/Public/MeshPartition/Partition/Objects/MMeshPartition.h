#pragma once

#include "Assets/Meshes/Types/FDetailView.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Jobs/Types/JobsTypes.h"
#include "Core/Threading/Types/TAtomic.h"
#include "MeshPartition/Partition/Types/FMeshPiece.h"
#include "MeshPartition/Partition/Types/PartitionTypes.h"

// Keeps a surface as pieces, each a mesh; builds only those that change, with the detail that its views can show
class MMeshPartition final
{
public: // Functions
    /** A partition with no pieces, that builds on InJobs, or at once without them, for InLoader to keep */
    MMeshPartition(class MJobSystem* InJobs, class MAssetLoader& InLoader, EPieceUse InUse = EPieceUse::Draw);

    /** Waits for the builds still running, and lets go of every mesh */
    ~MMeshPartition();

    MMeshPartition(const MMeshPartition&) = delete;
    MMeshPartition& operator=(const MMeshPartition&) = delete;

    /** Sets the pieces; Build makes the mesh of each one whose key changed */
    void SetPieces(const TArray<FMeshPiece>& InPieces, FPieceBuild Build);

    /** Gives the meshes of all pieces InMaterials instead of those that Build sets, from the next SetPieces on. With
     * another InKey, a hash of them, each mesh is kept as it is and only its materials change */
    void SetMaterials(TArray<FMeshMaterial> InMaterials, uint64 InKey);

    /** Sets what looks at the pieces: each leaves out of memory what is too fine for all of InViews; none keeps everything */
    void SetViews(TArray<FDetailView> InViews);

    /** Takes finished meshes and starts the builds that wait; returns the pieces that have a new mesh */
    TArray<int32> Update();

    /** Waits until every piece shows its last key, with the detail that the views need */
    void Finish();

    /** How many pieces there are */
    [[nodiscard]] int32 Num() const { return Pieces.Num(); }

    /** What piece Index is made from and where it is, as SetPieces got it */
    [[nodiscard]] const FMeshPiece& GetPiece(int32 Index) const { return Pieces[Index].Source; }

    /** The mesh to show for piece Index: its last finished one; empty before the first */
    [[nodiscard]] FAssetId GetMesh(int32 Index) const { return Pieces[Index].Shown; }

    /** How many times the triangles of piece Index are halved at least, as what is finer is left out */
    [[nodiscard]] int32 GetFirstLevel(int32 Index) const { return Pieces[Index].Level; }

    /** True once every piece has a mesh to show, though perhaps not its last */
    [[nodiscard]] bool HasEveryMesh() const;

    /** True while a piece does not show its last key and detail yet */
    [[nodiscard]] bool IsBuilding() const;

    /** How many meshes were built so far; one that only got other materials does not count */
    [[nodiscard]] int32 GetBuildCount() const { return BuildCount; }

private: // Types
    /** The build of one mesh, which its job fills in */
    struct LBuildLibrary final
    {
        /** The piece and its key, its finest levels to leave out, and the id its mesh gets */
        int32 Piece = 0;
        uint64 Key = 0;
        int32 Level = 0;
        FAssetId Id;

        /** The error up to which its levels are left out, and a mesh of the same shape to take it from; null to make it */
        float Error = 0.0f;
        TSharedPtr<const FMeshData> Source;

        /** The number of the triangles of Source when the mesh only gets other materials; else 0 */
        uint64 Shape = 0;

        /** What replaces the materials of the mesh; null for nothing */
        TSharedPtr<const TArray<FMeshMaterial>> Materials;

        /** The mesh, once bDone */
        FMeshData Mesh;

        /** Set by the worker once Mesh is ready */
        TAtomic<bool> bDone = false;
    };

    /** One piece */
    struct FPiece final
    {
        /** What it is made from, and where it is */
        FMeshPiece Source;

        /** How far each level of its mesh strays, in centimeters; empty until its full mesh was built */
        TArray<float> Errors;

        /** The sphere around its full mesh, in the space of the views */
        FVector Center;
        float Radius = 0.0f;

        /** How many of its finest levels it leaves out */
        int32 Level = 0;

        /** The mesh of its last key and Level */
        FAssetId Wanted;

        /** The mesh to show, held in the loader, with the key and the level it has */
        FAssetId Shown;
        uint64 ShownKey = 0;
        int32 ShownLevel = 0;

        /** Its running build, or null */
        TSharedPtr<LBuildLibrary> Build;
    };

private: // Functions
    /** Shows the mesh Id for Piece, holding it in the loader and letting go of the one before */
    void Show(FPiece& Piece, FAssetId Id, uint64 Key = 0, int32 Level = 0);

    /** The build of what piece Index wants */
    [[nodiscard]] TSharedPtr<LBuildLibrary> MakeBuild(int32 Index) const;

    /** Keeps the errors and the sphere of Piece's full mesh, once it shows it */
    void Measure(FPiece& Piece) const;

    /** Sets the mesh that Piece wants for its key and the views */
    void PickDetail(FPiece& Piece) const;

    /** Starts one job that makes the meshes of Builds with the last build function */
    void Start(TArray<TSharedPtr<LBuildLibrary>> Builds);

private: // Variables
    /** Runs the builds, or null to build at once; the application owns it */
    class MJobSystem* Jobs;

    /** Keeps the meshes; the application owns it */
    class MAssetLoader& Loader;

    /** What the pieces are for */
    EPieceUse Use = EPieceUse::Draw;

    /** The pieces */
    TArray<FPiece> Pieces;

    /** What looks at the pieces */
    TArray<FDetailView> Views;

    /** What replaces the materials of every mesh, or null, and a hash of it */
    TSharedPtr<const TArray<FMeshMaterial>> Materials;
    uint64 MaterialKey = 0;

    /** Makes the mesh of a piece for its last key */
    TSharedPtr<const FPieceBuild> BuildMesh;

    /** The jobs that may still run */
    TArray<FJobHandle> Running;

    /** True while every piece shows what it wants and no view can change that, so there is nothing to look at */
    bool bSettled = false;

    /** How many meshes were built so far, those with only new materials left out */
    int32 BuildCount = 0;
};
