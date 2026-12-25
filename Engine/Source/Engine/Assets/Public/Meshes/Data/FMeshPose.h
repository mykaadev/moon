#pragma once

#include "CoreMinimal.h"
#include "Math/FMatrix44.h"
#include "Math/FTransform.h"

// A mesh with its nodes and bones in one pose, as it is drawn
struct FMeshPose final
{
    /** The mesh */
    TSharedPtr<const struct FMeshData> Mesh;

    /** Where each of its nodes is, relative to its parent */
    TArray<FTransform> Nodes;

    /** Where each of its nodes is, in the space of the mesh */
    TArray<FMatrix44> Places;

    /** How each of its bones moves its corners */
    TArray<FMatrix44> Bones;

    /** The lowest and the highest corner of a box around all its corners in this pose */
    FVector BoundsMin;
    FVector BoundsMax;
};
