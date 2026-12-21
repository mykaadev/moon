#pragma once

#include "CoreMinimal.h"
#include "Meshes/Data/FMeshCluster.h"
#include "Meshes/Data/FMeshData.h"

// Cuts any triangle mesh into clusters for a graphics card, or into large pieces that are meshes of their own
class FMeshClusters final
{
public: // Functions
    FMeshClusters() = delete;

    /** The clusters of every section of Data, each of at most MaxTriangles triangles, up to 512, of one section */
    [[nodiscard]] static FMeshClusterSet Split(const FMeshData& Data, int32 MaxTriangles = SmallCluster);

    /** Cuts Data into clusters drawn on their own: puts its triangles in their order and fills its Clusters */
    static void Cut(FMeshData& Data);

    /** The pieces of Data's full mesh, without its parts, each of at most MaxTriangles triangles of any material */
    [[nodiscard]] static FMeshClusterSet SplitPieces(const FMeshData& Data, int32 MaxTriangles);

    /** Updates the clusters that touch a box after corners in it moved, and returns those that changed */
    static TArray<int32> Update(FMeshClusterSet& Set, const FMeshData& Data, const FVector& Min, const FVector& Max);

    /** The clusters whose boxes touch the box from Min to Max */
    [[nodiscard]] static TArray<int32> FindInBox(const FMeshClusterSet& Set, const FVector& Min, const FVector& Max);

    /** True when every triangle of Cluster shows its back to Eye, so it need not be drawn */
    [[nodiscard]] static bool FacesAway(const FMeshCluster& Cluster, const FVector& Eye);

    /** Cluster Index of Set as a mesh with up to Levels levels of detail; its border stays the same in each */
    [[nodiscard]] static FMeshData MakeMesh(const FMeshData& Data, const FMeshClusterSet& Set, int32 Index, int32 Levels);

public: // Variables
    /** The triangles of a cluster that a graphics card draws at once */
    static constexpr int32 SmallCluster = 128;

private: // Functions
    /** Adds the clusters of Triangles, each small enough for a graphics card */
    static void SplitSmall(FMeshClusterSet& Set, const FMeshData& Data, TArrayView<const int32> Triangles, int32 MaxTriangles);

    /** The triangles of Section of Data by number */
    [[nodiscard]] static TArray<int32> GetTriangles(const FMeshData& Data, const FMeshSection& Section);

    /** Adds the clusters of Triangles, halved along their longest side until they are small enough */
    static void SplitLarge(FMeshClusterSet& Set, const FMeshData& Data, TArray<int32> Triangles, int32 MaxTriangles);

    /** Sets the box, the sphere, the cone and the key of Cluster from its triangles */
    static void Measure(FMeshCluster& Cluster, const FMeshClusterSet& Set, const FMeshData& Data);

    /** Marks the sections of Data whose triangles close a solid with the others of their part and level */
    static void MarkClosed(FMeshData& Data);

    /** True when the triangles of Sections of Data close solids whose fronts are outside */
    [[nodiscard]] static bool IsClosed(
        const FMeshData& Data, TArrayView<const int32> Sections, TArrayView<const int32> Places);

    /** By corner of Data, a number that corners at the same place share */
    [[nodiscard]] static TArray<int32> GetPlaces(const FMeshData& Data);

    /** The middle of Data's triangle Triangle, times 3 */
    [[nodiscard]] static FVector GetMiddle(const FMeshData& Data, int32 Triangle);

    /** The corner Corner of Data's triangle Triangle */
    [[nodiscard]] static uint32 GetCorner(const FMeshData& Data, int32 Triangle, int32 Corner);

    /** The material of each of Data's triangles, by number */
    [[nodiscard]] static TArray<int32> GetMaterials(const FMeshData& Data);

    /** Adds a simpler level of detail of Mesh made from its last one; false when it would save too little */
    [[nodiscard]] static bool AddLevel(FMeshData& Mesh, int32 Level);
};
