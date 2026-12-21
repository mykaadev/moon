#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Jobs/JobsTypes.h"
#include "Meshes/Data/FDetailView.h"
#include "Partition/Data/FMeshPiece.h"
#include "Partition/PartitionTypes.h"
#include "Threading/TAtomic.h"

// Keeps a surface as pieces, each a mesh; builds only those that change, with the detail that its views can show
class MMeshPartition final
{
public: // Functions
    /** A partition with no pieces, that builds on InJobs, or at once without them, for InLoader to keep */
    MMeshPartition(class MJobSystem* InJobs, class MAssetLoader& InLoader);

    /** Waits for the builds still running, and lets go of every mesh */
    ~MMeshPartition();

    MMeshPartition(const MMeshPartition&) = delete;
    MMeshPartition& operator=(const MMeshPartition&) = delete;

    /** Sets the pieces; Build makes the mesh of each one whose key changed */
    void SetPieces(const TArray<FMeshPiece>& InPieces, FPieceBuild Build);

    /** Sets what looks at the pieces: each leaves out the levels too fine for all of InViews; none keeps every level */
    void SetViews(TArray<FDetailView> InViews) { Views = MoveTemp(InViews); }

    /** Takes finished meshes and starts the builds that wait; returns the pieces that have a new mesh */
    TArray<int32> Update();

    /** Waits until every piece shows its last key, with the detail that the views need */
    void Finish();

    /** How many pieces there are */
    [[nodiscard]] int32 Num() const { return Pieces.Num(); }

    /** The mesh to show for piece Index: its last finished one; empty before the first */
    [[nodiscard]] FAssetId GetMesh(int32 Index) const { return Pieces[Index].Shown; }

    /** How many of its finest levels piece Index leaves out */
    [[nodiscard]] int32 GetFirstLevel(int32 Index) const { return Pieces[Index].Level; }

    /** True once every piece has a mesh to show, though perhaps not its last */
    [[nodiscard]] bool HasEveryMesh() const;

    /** True while a piece does not show its last key and detail yet */
    [[nodiscard]] bool IsBuilding() const;

    /** How many meshes were built so far */
    [[nodiscard]] int32 GetBuildCount() const { return BuildCount; }

private: // Types
    /** The build of one mesh, which its job fills in */
    struct FBuild final
    {
        /** The piece, its finest levels to leave out, and the id its mesh gets */
        int32 Piece = 0;
        int32 Level = 0;
        FAssetId Id;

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

        /** The mesh to show, held in the loader */
        FAssetId Shown;

        /** Its running build, or null */
        TSharedPtr<FBuild> Build;
    };

private: // Functions
    /** Shows the mesh Id for Piece, holding it in the loader and letting go of the one before */
    void Show(FPiece& Piece, FAssetId Id);

    /** Keeps the errors and the sphere of Piece's full mesh, once it shows it */
    void Measure(FPiece& Piece) const;

    /** Sets the mesh that Piece wants for its key and the views */
    void PickDetail(FPiece& Piece) const;

    /** Starts one job that makes the meshes of Builds with the last build function */
    void Start(TArray<TSharedPtr<FBuild>> Builds);

private: // Variables
    /** Runs the builds, or null to build at once; the application owns it */
    class MJobSystem* Jobs;

    /** Keeps the meshes; the application owns it */
    class MAssetLoader& Loader;

    /** The pieces */
    TArray<FPiece> Pieces;

    /** What looks at the pieces */
    TArray<FDetailView> Views;

    /** Makes the mesh of a piece for its last key */
    TSharedPtr<const FPieceBuild> BuildMesh;

    /** The jobs that may still run */
    TArray<FJobHandle> Running;

    /** How many meshes were built so far */
    int32 BuildCount = 0;
};
