#pragma once

#include "CoreMinimal.h"
#include "Meshes/Data/FDetailView.h"

// Picks levels of detail by how far they stray, as every view of the engine does: meshes, clusters and shadows
class FMeshDetail final
{
public: // Functions
    FMeshDetail() = delete;

    /** The least error that Views allow at the nearest point of a sphere, in centimeters; 0 without a view */
    [[nodiscard]] static float GetAllowedError(
        TArrayView<const FDetailView> Views, const FVector& Center, float Radius);

    /** The simplest level whose error in Errors, which grow, is at most Allowed; 0 when there is none */
    [[nodiscard]] static int32 PickLevel(TArrayView<const float> Errors, float Allowed);

    /** The same when level Current shows now: a simpler one comes a little late, so it does not flip at a limit */
    [[nodiscard]] static int32 PickLevel(TArrayView<const float> Errors, float Allowed, int32 Current);

    /** True when View shows cluster Cluster of Data: it strays little enough, and what is simpler strays too much */
    [[nodiscard]] static bool IsClusterShown(const struct FMeshData& Data, int32 Cluster, const FDetailView& View);

public: // Variables
    /** The share of the allowed error that a simpler level must stay below to take over */
    static constexpr float Slack = 0.15f;
};
