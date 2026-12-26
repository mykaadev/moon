#pragma once

#include "Assets/Meshes/Types/FMeshCluster.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"

// Makes simpler and simpler copies of a mesh's clusters. Clusters side by side become a group, whose triangles are
// halved while its border stays, and are cut into clusters again, until one is left. As groups keep their borders,
// any mix of levels fits without a gap, as long as the clusters of a group change together
class LClusterLevelsLibrary final
{
public: // Functions
    LClusterLevelsLibrary() = delete;

    /** Adds the simpler copies of Set's clusters to it, their triangles to Data's indices and their groups to Groups.
     * bKeepBorder leaves the corners of open edges where they are */
    static void Add(FMeshData& Data, FMeshClusterSet& Set, TArray<FMeshClusterGroup>& Groups, class MJobSystem* Jobs,
        bool bKeepBorder);

private: // Types
    // The clusters that are made simpler together, and what came of it
    struct FWork final
    {
        /** The clusters, by number */
        TArray<int32> Clusters;

        /** The corners of the simpler triangles, those of each cluster in a row; none when too little was saved */
        TArray<uint32> Corners;

        /** How many triangles each of the simpler clusters has */
        TArray<int32> Counts;

        /** The most the simpler triangles stray from the clusters, in centimeters */
        float Error = 0.0f;
    };

    // A bone that moves some of the corners that are made simpler together
    struct FBend final
    {
        /** The bone among the mesh's */
        int32 Bone = 0;

        /** Where it turns, in the space of the mesh at rest */
        FVector Joint;

        /** How much of the corners follows it, added up */
        float Share = 0.0f;

        /** How far from the joint they are on average: as far as they move when it turns by one radian */
        float Reach = 0.0f;
    };

private: // Functions
    /** Adds the simpler copies of the clusters Pending, all of one section, level by level */
    static void AddSection(FMeshData& Data, FMeshClusterSet& Set, TArray<FMeshClusterGroup>& Groups,
        TArray<int32> Pending, TArrayView<const uint32> Places, TArrayView<const uint8> Fixed, class MJobSystem* Jobs,
        bool bKeepBorder);

    /** Puts clusters that share the most corners into groups */
    [[nodiscard]] static TArray<FWork> MakeGroups(const FMeshData& Data, const FMeshClusterSet& Set,
        TArrayView<const int32> Pending, TArrayView<const uint32> Places);

    /** By corner, 1 where it must stay: Fixed ones, and those that several of Works share */
    [[nodiscard]] static TArray<uint8> FindBorders(const FMeshData& Data, const FMeshClusterSet& Set,
        TArrayView<const FWork> Works, TArrayView<const uint32> Places, TArrayView<const uint8> Fixed);

    /** Halves the triangles of Work's clusters and cuts them into clusters again */
    static void Simplify(FWork& Work, const FMeshData& Data, const FMeshClusterSet& Set,
        TArrayView<const uint8> Borders, bool bKeepBorder);

    /** The bones that move the corners Sources of Data the farthest, none for a mesh without bones. A corner that follows
     * them otherwise than the surface around it strays in a pose, though it lies flat at rest */
    [[nodiscard]] static TArray<FBend> FindBends(const FMeshData& Data, TArrayView<const uint32> Sources);

    /** For each of Vertices, which are the corners Sources of Data: its normal, its texture coordinate and how much of it
     * follows each of Bends */
    [[nodiscard]] static TArray<float> GetAttributes(const FMeshData& Data, TArrayView<const FMeshVertex> Vertices,
        TArrayView<const uint32> Sources, TArrayView<const FBend> Bends);

    /** How far the normals of the corners that Simple leaves out of Corners differ from what is around them, on average:
     * 0 for a flat or an even bend, much for rough rock */
    [[nodiscard]] static float GetLostTurn(
        TArrayView<const FMeshVertex> Vertices, TArrayView<const uint32> Corners, TArrayView<const uint32> Simple);

    /** Gives the tip of each needle among the triangles Corners of Vertices to the triangle beyond its longest side. The
     * surface stays as it is, and no pixel falls between it and the needle */
    static void TurnNeedles(TArrayView<const FMeshVertex> Vertices, TArray<uint32>& Corners);

    /** The corner after Corner in its triangle */
    [[nodiscard]] static int32 GetNext(int32 Corner);

    /** How high the triangle A, B, C is over its longest side, as a share of that side */
    [[nodiscard]] static float GetHeightShare(const FVector& A, const FVector& B, const FVector& C);

    /** The group of Work's clusters, with a sphere around all that they were made from */
    [[nodiscard]] static FMeshClusterGroup MakeGroup(
        const FWork& Work, const FMeshClusterSet& Set, TArrayView<const FMeshClusterGroup> Groups);
};
