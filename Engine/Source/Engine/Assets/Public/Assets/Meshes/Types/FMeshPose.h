#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FMatrix44.h"
#include "Core/Math/Types/FTransform.h"

// A corner of a mesh that no bone moves, in the space of the mesh
struct FPosedCorner final
{
    /** Where it is */
    FVector Position;

    /** The direction the surface faces there, and the one in which the texture's U grows */
    FVector Normal;
    FVector Tangent;
};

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

    /** Where each of its corners is, for a mesh that something else than bones moves, such as cloth; else empty */
    TArray<FPosedCorner> Corners;

    /** The lowest and the highest corner of a box around all its corners in this pose */
    FVector BoundsMin;
    FVector BoundsMax;
};
