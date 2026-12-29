#pragma once

#include "Assets/Meshes/Types/FMeshCluster.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"

// Makes simpler and simpler copies of a mesh's clusters. Clusters side by side become a group, whose triangles are
// halved while its border stays, and are cut into clusters again, until little is left. As groups keep their borders,
// any mix of levels fits without a gap, as long as the clusters of a group change together. Leaves and other loose
// pieces have no border: half of them go, and those that stay grow to the same area
class LClusterLevelsLibrary final
{
public: // Functions
    LClusterLevelsLibrary() = delete;

    /** Adds the simpler copies of Set's clusters to it, their triangles to Data's indices and their groups to Groups.
     * bKeepBorder leaves the corners of open edges where they are */
    static void Add(FMeshData& Data, FMeshClusterSet& Set, TArray<FMeshClusterGroup>& Groups, class MJobSystem* Jobs,
        bool bKeepBorder);

private: // Types
    // A corner of a loose piece that grew
    struct FGrown final
    {
        /** The corner of the mesh that it is a copy of, but for its place */
        uint32 Source = 0;

        /** The first of the grown corners that lies at the same place */
        uint32 Place = 0;

        /** Where it is, in centimeters */
        FVector Position;
    };

    // Triangles that no others touch, such as a leaf
    struct FPiece final
    {
        /** Its triangles, by number */
        TArray<int32> Triangles;

        /** Its middle, its longest way as a direction, and how long and how wide it is, in centimeters */
        FVector Center;
        FVector Along;
        float Length = 0.0f;
        float Width = 0.0f;

        /** The way across a flat or bent blade; zero for a piece that is no blade */
        FVector Across;

        /** The way its triangles face, each as much as it is large: short when it has both sides of a blade */
        FVector Facing;

        /** How large its triangles are together, in square centimeters */
        float Area = 0.0f;

        /** True when one of its corners must stay where it is */
        bool bLocked = false;
    };

    // The clusters that are made simpler together, and what came of it
    struct FWork final
    {
        /** The clusters, by number */
        TArray<int32> Clusters;

        /** The corners of the simpler triangles, those of each cluster in a row; none when too little was saved */
        TArray<uint32> Corners;

        /** The corners that Corners names when loose pieces grew; none when it names those of the mesh */
        TArray<FGrown> Grown;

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
        TArray<int32> Pending, TArray<uint32>& Places, TArray<uint8>& Fixed, class MJobSystem* Jobs, bool bKeepBorder);

    /** Adds the corners that grew in Work to Data, Places and Fixed, and lets Work's triangles name them there */
    static void AddGrown(FWork& Work, FMeshData& Data, TArray<uint32>& Places, TArray<uint8>& Fixed);

    /** The pieces of the triangles Corners of Vertices that touch no other. Places has a number for each place, the same for
     * corners that share it, and Locks is not 0 for corners that must stay */
    [[nodiscard]] static TArray<FPiece> FindLoose(TArrayView<const FMeshVertex> Vertices, TArrayView<const uint32> Corners,
        TArrayView<const uint32> Places, TArrayView<const uint8> Locks);

    /** The way across Piece, whose Along is known; zero when it is no blade, such as a small stone */
    [[nodiscard]] static FVector FindAcross(const FPiece& Piece, TArrayView<const FMeshVertex> Vertices, TArrayView<const uint32> Corners);

    /** Leaves out half of the pieces Loose and lets the others grow to the same area. False when that saves too little */
    [[nodiscard]] static bool Thin(FWork& Work, const FMeshData& Data, TArrayView<const FMeshVertex> Vertices,
        TArrayView<const uint32> Corners, TArrayView<const uint32> Sources, TArrayView<const uint32> Places,
        TArrayView<const FPiece> Loose);

    /** True when a copy of Work with After corners in Clusters clusters, in place of Before corners, is worth having */
    [[nodiscard]] static bool IsWorthwhile(const FWork& Work, int32 Before, int32 After, int32 Clusters);

    /** Puts clusters that share the most corners into groups */
    [[nodiscard]] static TArray<FWork> MakeGroups(const FMeshData& Data, const FMeshClusterSet& Set,
        TArrayView<const int32> Pending, TArrayView<const uint32> Places);

    /** By corner, 1 where it must stay: Fixed ones, and those that several of Works share */
    [[nodiscard]] static TArray<uint8> FindBorders(const FMeshData& Data, const FMeshClusterSet& Set,
        TArrayView<const FWork> Works, TArrayView<const uint32> Places, TArrayView<const uint8> Fixed);

    /** Halves the triangles of Work's clusters and cuts them into clusters again */
    static void Simplify(FWork& Work, const FMeshData& Data, const FMeshClusterSet& Set,
        TArrayView<const uint32> Places, TArrayView<const uint8> Borders, bool bKeepBorder);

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

    /** How large the triangles Corners of Vertices are together, in square centimeters */
    [[nodiscard]] static float GetArea(TArrayView<const FMeshVertex> Vertices, TArrayView<const uint32> Corners);

    /** The corner after Corner in its triangle */
    [[nodiscard]] static int32 GetNext(int32 Corner);

    /** How high the triangle A, B, C is over its longest side, as a share of that side */
    [[nodiscard]] static float GetHeightShare(const FVector& A, const FVector& B, const FVector& C);

    /** The group of Work's clusters, with a sphere around all that they were made from */
    [[nodiscard]] static FMeshClusterGroup MakeGroup(
        const FWork& Work, const FMeshClusterSet& Set, TArrayView<const FMeshClusterGroup> Groups);
};
