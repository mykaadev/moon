#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// One piece of a partition: what its mesh is made from, and where it is
struct FMeshPiece final
{
    /** A hash of all that its mesh is made from, but not of its detail */
    uint64 Key = 0;

    /** Where its mesh is in the space of the partition's views */
    FVector Origin;

    /** What it is drawn with instead of the materials of its mesh, by MPieceChildren; empty for those */
    FAssetId Material;
};
