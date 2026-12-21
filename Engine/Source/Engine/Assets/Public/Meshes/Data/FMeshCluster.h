#pragma once

#include "CoreMinimal.h"

// Triangles of a mesh that lie together, with what decides whether and how finely they are drawn
struct FMeshCluster final
{
    /** The first of its triangles in the set's Triangles, and how many there are */
    int32 FirstTriangle = 0;
    int32 TriangleCount = 0;

    /** The section of the mesh that holds all its triangles, or -1 when they come from several */
    int32 Section = -1;

    /** The box around it */
    FVector BoundsMin;
    FVector BoundsMax;

    /** The sphere around it */
    FVector Center;
    float Radius = 0.0f;

    /** The direction its triangles face on average */
    FVector ConeAxis;

    /** How far its triangles turn from ConeAxis: near 0 for flat ones, 1 when they face every way */
    float ConeCutoff = 1.0f;

    /** The most it strays from the full mesh, in centimeters; 0 in the full mesh */
    float Error = 0.0f;

    /** A hash of its corners; it changes when they do */
    uint64 Key = 0;
};

// The clusters of a mesh
struct FMeshClusterSet final
{
    /** The clusters */
    TArray<FMeshCluster> Clusters;

    /** The triangles of the mesh by number, those of each cluster in a row */
    TArray<int32> Triangles;
};
