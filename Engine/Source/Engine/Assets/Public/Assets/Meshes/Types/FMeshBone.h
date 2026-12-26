#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FMatrix44.h"

// A bone that moves corners of a mesh: one of its nodes, and where the corners were when they were bound to it
struct FMeshBone final
{
    /** The node among the mesh's that it follows; -1 when that is not in the scene of the file, and its corners stay */
    int32 Node = -1;

    /** Takes a corner from the mesh's space into the space of the node */
    FMatrix44 InverseBind = FMatrix44::Identity();

    /** The lowest corner of the box around the corners it moves, in the space of its node */
    FVector BoundsMin;

    /** The highest corner of that box */
    FVector BoundsMax;
};

// Which bones move a corner, and how much
struct FMeshWeights final
{
    /** The most bones that one corner follows */
    static constexpr int32 MaxBones = 8;

    /** What the weights of a corner add up to; a corner without bones has 0 */
    static constexpr uint32 Whole = 65535;

    /** The bones among the mesh's, the strongest first */
    TStaticArray<uint16, MaxBones> Bones = {};

    /** The share of each one of Whole */
    TStaticArray<uint16, MaxBones> Weights = {};
};
