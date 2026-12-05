#pragma once

#include "CoreMinimal.h"
#include "Meshes/Data/FMeshData.h"

// Questions about a mesh held on the CPU: where its nodes are, which triangle a line meets
// first, which points make its hull. Finish prepares a mesh made in code for them
//
//     const int32 Wheel = FMeshes::FindNode(Rover, "Wheel_FL");
//     const FTransform WheelPlace = FMeshes::GetNodeTransform(Rover, Wheel);
//     if (const TOptional<float> Hit = FMeshes::Raycast(Rover, Eye, Forward, 10000.0f)) { ... }
class FMeshes final
{
public: // Functions
    FMeshes() = delete;

    /** Sets Data's box around the corners of the full mesh, and builds its tree of boxes around the full mesh's triangles */
    static void Finish(FMeshData& Data);

    /** How far along the line from Start toward Direction it meets the nearest triangle of the full mesh, from either side, in lengths of Direction, up to MaxDistance; unset when it meets none. Needs Finish */
    [[nodiscard]] static TOptional<float> Raycast(const FMeshData& Data, const FVector& Start, const FVector& Direction, float MaxDistance);

    /** The node called Name among Data's, or -1 when there is none */
    [[nodiscard]] static int32 FindNode(const FMeshData& Data, FStringView Name);

    /** Where Node is in the mesh's space in the rest pose; the identity for -1. Exact while the nodes above it have even scale */
    [[nodiscard]] static FTransform GetNodeTransform(const FMeshData& Data, int32 Node);

    /** The corners that the full mesh's triangles use, in the order they are stored: the points of its convex hull */
    [[nodiscard]] static TArray<FVector> GetHullPoints(const FMeshData& Data);

private:
    /** The number of each triangle of the full mesh, counting from the first index in threes */
    [[nodiscard]] static TArray<int32> GetFullTriangles(const FMeshData& Data);

    /** Where the line from Start along Direction meets the triangle A, B, C from either side, in lengths of Direction; unset when it misses or meets it behind Start */
    [[nodiscard]] static TOptional<float> IntersectTriangle(const FVector& Start, const FVector& Direction, const FVector& A, const FVector& B, const FVector& C);

    /** Where the line enters the box from Min to Max, in lengths of its direction, given one over each part of the direction; unset when it misses it within MaxDistance */
    [[nodiscard]] static TOptional<float> IntersectBox(const FVector& Start, const FVector& InverseDirection, const FVector& Min, const FVector& Max, float MaxDistance);

    /** The part of Vector along Axis: 0 for X, 1 for Y, 2 for Z */
    [[nodiscard]] static float GetAxis(const FVector& Vector, int32 Axis);
};
