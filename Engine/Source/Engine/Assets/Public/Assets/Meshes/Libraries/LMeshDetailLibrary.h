#pragma once

#include "Assets/Meshes/Types/FDetailView.h"
#include "Core/CoreMinimal.h"

// Picks detail by how far it strays from the full mesh, as every view of the engine does
class LMeshDetailLibrary final
{
public: // Functions
    LMeshDetailLibrary() = delete;

    /** The least error that Views allow at the nearest point of a sphere, in centimeters; 0 without a view */
    [[nodiscard]] static float GetAllowedError(
        TArrayView<const FDetailView> Views, const FVector& Center, float Radius);

    /** The simplest level whose error in Errors, which grow, is at most Allowed; 0 when there is none */
    [[nodiscard]] static int32 PickLevel(TArrayView<const float> Errors, float Allowed);

    /** The same when level Current shows now: a simpler one comes a little late, so it does not flip at a limit */
    [[nodiscard]] static int32 PickLevel(TArrayView<const float> Errors, float Allowed, int32 Current);

    /** True when View shows cluster Cluster of Data: it strays little enough, and what is simpler strays too much */
    [[nodiscard]] static bool IsClusterShown(const struct FMeshData& Data, int32 Cluster, const FDetailView& View);

    /** The blocks of Data's clusters, section after section, each of BlockSize clusters but the last of a section */
    [[nodiscard]] static TArray<struct FMeshClusterBlock> GetClusterBlocks(const struct FMeshData& Data);

    /** By group of Data's clusters, the most error of it and of those after it in its section: when a view allows this
     * for the whole mesh, no cluster from the group's first one on shows */
    [[nodiscard]] static TArray<float> GetLaterErrors(const struct FMeshData& Data);

    /** By group of Data's clusters, how many clusters of its section a view shows at most when it shows none from the group's
     * first one on */
    [[nodiscard]] static TArray<int32> GetMostShown(const struct FMeshData& Data);

    /** By corner of Data's body, the error from which on no view needs it: a view that allows less may show a cluster with it. 0 for the corners of parts */
    [[nodiscard]] static TArray<float> GetCornerErrors(const struct FMeshData& Data);

    /** From all corners of Data's body to the fewest, the counts worth telling apart: each is a good part less than the one before.
     * Just one level when its corners are not in the order of LMeshClustersLibrary::PutCornersInOrder */
    [[nodiscard]] static TArray<struct FMeshCornerLevel> GetCornerLevels(const struct FMeshData& Data);

    /** The level of Levels with the fewest corners that is enough for views that allow Allowed, when level Current shows now: one
     * with fewer comes a little late */
    [[nodiscard]] static int32 PickCornerLevel(TArrayView<const struct FMeshCornerLevel> Levels, float Allowed, int32 Current);

    /** True when View may show clusters of Block at their level; false when it shows none of them */
    [[nodiscard]] static bool MayShowBlock(const struct FMeshClusterBlock& Block, const FDetailView& View);

    /** Grows the sphere at Center until it holds the one at Other too, and a little more for rounding */
    static void Enclose(FVector& Center, float& Radius, const FVector& Other, float OtherRadius);

public: // Variables
    /** How many clusters a block has: as many as one group of the culling shader tests */
    static constexpr int32 BlockSize = 64;

    /** The share of the allowed error that a simpler level must stay below to take over */
    static constexpr float Slack = 0.15f;

private: // Variables
    /** The most that a level of corners may have of those of the level before */
    static constexpr float CornerShare = 0.75f;

    /** How much larger than what it holds a sphere is made, so that rounding leaves nothing out */
    static constexpr float SphereMargin = 1.0001f;

    /** The share of an error that a test of many clusters gives up, so that rounding hides none of them */
    static constexpr float ErrorMargin = 0.001f;
};
