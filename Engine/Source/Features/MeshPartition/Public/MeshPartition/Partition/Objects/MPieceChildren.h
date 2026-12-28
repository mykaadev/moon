#pragma once

#include "Core/CoreMinimal.h"
#include "MeshPartition/Partition/Objects/MMeshPartition.h"
#include "World/Types/FEntity.h"

// Shows a partition under an entity, each piece as a generated child. Pieces of another layout replace the last ones all
// together, once every new mesh is built
class MPieceChildren final
{
public: // Functions
    /** What a system adds to a child that shows a piece, such as a collider */
    using FShowPiece = TFunction<void(FEntity Child, int32 Piece)>;

    /** No pieces yet. The children of InMaker get names with InLabel; the one with the key InKept is not a piece */
    MPieceChildren(class MJobSystem* InJobs, class MAssetLoader& InLoader, FEntity InMaker, FStringView InLabel, uint64 InKept = UINT64_MAX);

    /** The partition whose pieces to set. Layout stands for what all pieces share, such as where they lie: while it stays the
     * same, each piece changes on its own */
    [[nodiscard]] MMeshPartition& Choose(uint64 Layout);

    /** Shows the meshes that are finished, and calls Show for each child with another one */
    void Update(const FShowPiece& Show = {});

    /** Brings every child that shows a mesh up to date, such as after a change that needs no new mesh */
    void ShowAll(const FShowPiece& Show = {});

    /** Waits until the pieces of a new layout are built; the next Update shows them */
    void Finish();

    /** Sets what looks at the pieces, as MMeshPartition::SetViews does */
    void SetViews(const TArray<FDetailView>& Views);

    /** The child of piece Piece of those that were set last, at its place; made when there is none */
    [[nodiscard]] FEntity GetChild(int32 Piece);

    /** True once it shows pieces */
    [[nodiscard]] bool IsShown() const { return Shown.IsValid(); }

    /** True while something else than what was set last shows */
    [[nodiscard]] bool IsBuilding() const { return Next.IsValid() || (Shown.IsValid() && Shown->IsBuilding()); }

    /** How many meshes were built for the pieces so far */
    [[nodiscard]] int32 GetBuildCount() const;

private: // Functions
    /** Shows the mesh of piece Piece on its child */
    void ShowPiece(int32 Piece, const FShowPiece& Show);

    /** The child of piece Piece, at Location */
    [[nodiscard]] FEntity FindOrMake(int32 Piece, const FVector& Location);

private: // Variables
    /** What the partitions build with; the application owns them */
    class MJobSystem* Jobs;
    class MAssetLoader& Loader;

    /** The entity above the children, the word in their names, and the key of the child that is not a piece */
    FEntity Maker;
    FString Label;
    uint64 Kept;

    /** The pieces that show, those that replace them once they are all built, and the layouts of both */
    TUniquePtr<MMeshPartition> Shown;
    TUniquePtr<MMeshPartition> Next;
    uint64 ShownLayout = 0;
    uint64 NextLayout = 0;

    /** By piece: its child. Kept, as a walk through all children for each piece would take long; one may be gone, or not made yet */
    TArray<FEntity> Children;
};
