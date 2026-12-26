#pragma once

#include "Assets/Meshes/Types/FMeshCluster.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"

// Cuts any triangle mesh into clusters for a graphics card, or into large pieces that are meshes of their own
class LMeshClustersLibrary final
{
public: // Functions
    LMeshClustersLibrary() = delete;

    /** The clusters of every section of Data, each of at most MaxTriangles triangles, up to 512, of one section */
    [[nodiscard]] static FMeshClusterSet Split(const FMeshData& Data, int32 MaxTriangles = SmallCluster);

    /** Cuts Data into clusters drawn on their own, with simpler ones for what is far away: puts its triangles in their
     * order and fills its Clusters and ClusterGroups. Shares the work among Jobs when given.
     * With bKeepBorder open edges keep their corners at every distance, so pieces cut on their own fit side by side */
    static void Cut(FMeshData& Data, class MJobSystem* Jobs = nullptr, bool bKeepBorder = false);

    /** By how often triangles were made simpler, the most that this strays from Data's full mesh, in centimeters */
    [[nodiscard]] static TArray<float> GetLevelErrors(const FMeshData& Data);

    /** Leaves out of Data, a mesh that is cut, what is finer than a view that allows Error shows, to save memory. Its
     * border stays, so it still fits its neighbors */
    static void Trim(FMeshData& Data, float Error);

    /** Sets the box, the sphere, the cone and the key of Cluster from its triangles */
    static void Measure(FMeshCluster& Cluster, const FMeshClusterSet& Set, const FMeshData& Data);

    /** The triangles of Indices cluster by cluster, each of at most MaxTriangles; OutCounts gets how many each has */
    [[nodiscard]] static TArray<uint32> Order(TArrayView<const FMeshVertex> Vertices, TArrayView<const uint32> Indices,
        int32 MaxTriangles, TArray<int32>& OutCounts);

    /** The pieces of Data's full mesh, without its parts, each of at most MaxTriangles triangles of any material */
    [[nodiscard]] static FMeshClusterSet SplitPieces(const FMeshData& Data, int32 MaxTriangles);

    /** Updates the clusters that touch a box after corners in it moved, and returns those that changed */
    static TArray<int32> Update(FMeshClusterSet& Set, const FMeshData& Data, const FVector& Min, const FVector& Max);

    /** The clusters whose boxes touch the box from Min to Max */
    [[nodiscard]] static TArray<int32> FindInBox(const FMeshClusterSet& Set, const FVector& Min, const FVector& Max);

    /** True when every triangle of Cluster shows its back to Eye, so it need not be drawn */
    [[nodiscard]] static bool FacesAway(const FMeshCluster& Cluster, const FVector& Eye);

    /** Cluster Index of Set as a mesh of its own */
    [[nodiscard]] static FMeshData MakeMesh(const FMeshData& Data, const FMeshClusterSet& Set, int32 Index);

    /** By corner of Data, the first corner at the same place, as a seam or a hard edge splits corners */
    [[nodiscard]] static TArray<uint32> GetPlaces(const FMeshData& Data);

    /** A number for Point in the box from Min to Max, near the numbers of the points around it: the bits of its place in turn,
     * x, y, z, x, y, z and so on */
    [[nodiscard]] static uint64 GetPlaceKey(const FVector& Point, const FVector& Min, const FVector& Max);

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

    /** Sorts Group among those with centers from Min to Max: those that stray most first, then by place */
    [[nodiscard]] static uint64 GetOrderKey(const FMeshClusterGroup& Group, const FVector& Min, const FVector& Max);

    /** Fills Data's clusters and groups from Set and Groups, sorted for drawing, and its indices in their order */
    static void PutInOrder(FMeshData& Data, const FMeshClusterSet& Set, TArrayView<const FMeshClusterGroup> Groups);

    /** Puts the corners of Data, a mesh with bones, in the order in which simpler views let go of them: those that every view needs
     * first. So a far character has only its first corners moved */
    static void PutCornersInOrder(FMeshData& Data);

    /** Marks the sections of Data whose triangles close a solid with the others of their part */
    static void MarkClosed(FMeshData& Data);

    /** True when the triangles of Sections of Data close solids whose fronts are outside */
    [[nodiscard]] static bool IsClosed(
        const FMeshData& Data, TArrayView<const int32> Sections, TArrayView<const uint32> Places);

    /** Leaves out the corners that no triangle of Data uses, and sorts the others by their first use */
    static void DropUnusedCorners(FMeshData& Data);

    /** The middle of Data's triangle Triangle, times 3 */
    [[nodiscard]] static FVector GetMiddle(const FMeshData& Data, int32 Triangle);

    /** The corner Corner of Data's triangle Triangle */
    [[nodiscard]] static uint32 GetCorner(const FMeshData& Data, int32 Triangle, int32 Corner);

    /** The material of each of Data's triangles, by number */
    [[nodiscard]] static TArray<int32> GetMaterials(const FMeshData& Data);

private: // Variables
    /** Into how many steps, as a power of 2, the longest side of a mesh is cut to sort groups by their place */
    static constexpr int32 PlaceBits = 10;

    /** How often an error is doubled or halved from 1 centimeter at most when groups are sorted by it */
    static constexpr float MostDoublings = 100.0f;
};
