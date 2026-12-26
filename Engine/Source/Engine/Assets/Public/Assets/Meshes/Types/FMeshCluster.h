#pragma once

#include "Core/CoreMinimal.h"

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

    /** About how far it strays from the full mesh, in centimeters; 0 in the full mesh */
    float Error = 0.0f;

    /** How many times its triangles were made simpler; 0 in the full mesh */
    int32 Level = 0;

    /** The group of finer clusters it is a simpler copy of, or -1 in the full mesh */
    int32 Group = -1;

    /** The group it is in, which simpler clusters can take the place of, or -1 when it has none simpler */
    int32 Parent = -1;

    /** A hash of its corners; it changes when they do */
    uint64 Key = 0;
};

// Clusters side by side that simpler ones take the place of, all at once, so that no gap opens between levels
struct FMeshClusterGroup final
{
    /** The sphere around its clusters and around the groups they were made from; its distance decides for all */
    FVector Center;
    float Radius = 0.0f;

    /** About how far its simpler copy strays from the full mesh, in centimeters */
    float Error = 0.0f;

    /** Its first cluster among the mesh's, and how many follow each other */
    int32 FirstCluster = 0;
    int32 ClusterCount = 0;

    /** The section of its clusters */
    int32 Section = -1;
};

// Clusters of one section side by side in memory and mostly in space, so that one test can skip them all
struct FMeshClusterBlock final
{
    /** The section, and the block's first cluster among the mesh's and how many follow each other */
    int32 Section = -1;
    int32 FirstCluster = 0;
    int32 ClusterCount = 0;

    /** The sphere around its clusters */
    FVector Center;
    float Radius = 0.0f;

    /** The sphere around the spheres of the groups its clusters are in, whose distance decides for their levels */
    FVector DetailCenter;
    float DetailRadius = 0.0f;

    /** The most error of what is simpler than its clusters: when a view allows this, none of them shows */
    float MostError = 0.0f;

    /** The least error of its clusters: when a view allows less, all are too simple */
    float LeastError = 0.0f;
};

// The clusters of a mesh
struct FMeshClusterSet final
{
    /** The clusters */
    TArray<FMeshCluster> Clusters;

    /** The triangles of the mesh by number, those of each cluster in a row */
    TArray<int32> Triangles;
};
