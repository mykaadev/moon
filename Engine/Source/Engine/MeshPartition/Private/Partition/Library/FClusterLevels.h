#pragma once

#include "CoreMinimal.h"
#include "Meshes/Data/FMeshCluster.h"
#include "Meshes/Data/FMeshData.h"

// Makes simpler and simpler copies of a mesh's clusters. Clusters side by side become a group, whose triangles are
// halved while its border stays, and are cut into clusters again, until one is left. As groups keep their borders,
// any mix of levels fits without a gap, as long as the clusters of a group change together
class FClusterLevels final
{
public: // Functions
    FClusterLevels() = delete;

    /** Adds the simpler copies of Set's clusters to it, their triangles to Data's indices and their groups to Groups */
    static void Add(
        FMeshData& Data, FMeshClusterSet& Set, TArray<FMeshClusterGroup>& Groups, class MJobSystem* Jobs);

    /** True when the clusters of Section of Data can have simpler copies */
    [[nodiscard]] static bool CanSimplify(const FMeshData& Data, const FMeshSection& Section);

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

private: // Functions
    /** Adds the simpler copies of the clusters Pending, all of one section, level by level */
    static void AddSection(FMeshData& Data, FMeshClusterSet& Set, TArray<FMeshClusterGroup>& Groups,
        TArray<int32> Pending, TArrayView<const uint32> Places, TArrayView<const uint8> Fixed, class MJobSystem* Jobs);

    /** Puts clusters that share the most corners into groups */
    [[nodiscard]] static TArray<FWork> MakeGroups(const FMeshData& Data, const FMeshClusterSet& Set,
        TArrayView<const int32> Pending, TArrayView<const uint32> Places);

    /** By corner, 1 where it must stay: Fixed ones, and those that several of Works share */
    [[nodiscard]] static TArray<uint8> FindBorders(const FMeshData& Data, const FMeshClusterSet& Set,
        TArrayView<const FWork> Works, TArrayView<const uint32> Places, TArrayView<const uint8> Fixed);

    /** Halves the triangles of Work's clusters and cuts them into clusters again */
    static void Simplify(
        FWork& Work, const FMeshData& Data, const FMeshClusterSet& Set, TArrayView<const uint8> Borders);

    /** The group of Work's clusters, with a sphere around all that they were made from */
    [[nodiscard]] static FMeshClusterGroup MakeGroup(
        const FWork& Work, const FMeshClusterSet& Set, TArrayView<const FMeshClusterGroup> Groups);
};
