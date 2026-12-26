#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// A flat face of a blockout mesh
struct MSTRUCT() FBlockoutFace final
{
    /** A face with nothing around it yet */
    FBlockoutFace() = default;

    /** The face inside InCorners, of InMaterial */
    explicit FBlockoutFace(TArray<int32> InCorners, FAssetId InMaterial = FAssetId())
        : Corners(MoveTemp(InCorners))
        , Material(InMaterial)
    {
    }

    /** The points around it by their number. Seen from the side it faces, with X up and Y to the right, they go clockwise */
    MPROPERTY()
    TArray<int32> Corners;

    /** The material of this face alone; empty for that of the whole mesh */
    MPROPERTY()
    FAssetId Material;

    /** Faces that lie flat beside each other are one side of the mesh when they have the same number, as around a window */
    MPROPERTY()
    int32 Side = 0;

    /** True when both are the same */
    [[nodiscard]] bool operator==(const FBlockoutFace& Other) const = default;
};

// What a blockout mesh is made of: points, and the flat faces between them
struct MSTRUCT() FBlockoutSolid final
{
    /** Where the points are, in the space of the entity */
    MPROPERTY()
    TArray<FVector> Points;

    /** The faces */
    MPROPERTY()
    TArray<FBlockoutFace> Faces;

    /** True when both have the same points and faces */
    [[nodiscard]] bool operator==(const FBlockoutSolid& Other) const = default;
};
