#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"
#include "World/MSubsystem.h"

// Places the meshes of every Rock Scatter in the world, so a scene holds a few settings
// instead of thousands of rocks. The meshes become generated children of their scatter,
// without the keep-out areas. A world that has a Rock Scatter makes this subsystem:
//
//     MRockScatter::RegisterModule(Types);   // in the game's RegisterComponents
//
// In a game it places them once, after the first physics step, when the ground's collider is
// there to rest them on. In an editor it places them again whenever a scatter, a keep-out
// area or a scatter's ground changes. SetTotalCount sets how many meshes all scatters place
// together, each keeping its share
class MRockScatter final : public MSubsystem
{
public: // Functions
    /** Registers the scatter's components with Types, so scenes save them and Details edits them, and the subsystem that worlds with a scatter make, in games and editors */
    static void RegisterModule(class MComponentRegistry& Types);

    /** Sets how many meshes all scatters place together, each keeping its share of the scenes' counts; unset keeps each scatter's own count */
    void SetTotalCount(TOptional<int32> InTotalCount) { TotalCount = InTotalCount; }

    //~ Begin MSubsystem
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;
    void OnEditUpdate(MWorld& World, float DeltaTime) override;
    //~ End MSubsystem

private:
    // An area to leave empty: a strip from Start to End, Radius wide on each side
    struct FKeepOut final
    {
        /** The ends of the strip, in centimeters on the ground's plane */
        FVector2 Start;
        FVector2 End;

        /** Half the strip's width, in centimeters */
        float Radius = 0.0f;
    };

    /** Removes the meshes that each scatter of Placing placed before, then places them again, its share of the total count of Sources, the world's active scatters; logs how many each placed */
    void ScatterAll(MWorld& World, TArrayView<const MEntity> Sources, TArrayView<const MEntity> Placing) const;

    /** Destroys the meshes that Source placed */
    static void ClearGenerated(MEntity Source);

    /** The keep-out areas of the world's active entities */
    [[nodiscard]] static TArray<FKeepOut> GatherKeepOuts(MWorld& World);

    /** The world's active scatters, in the world's order */
    [[nodiscard]] static TArray<MEntity> GatherSources(MWorld& World);

    /** Places the meshes of the scatter on Source, Count of them, away from KeepOuts; returns how many it placed */
    static int32 Scatter(MWorld& World, MEntity Source, int32 Count, TArrayView<const FKeepOut> KeepOuts);

    /** True when Point lies inside one of KeepOuts */
    [[nodiscard]] static bool IsKeptOut(FVector2 Point, TArrayView<const FKeepOut> KeepOuts);

    /** The kind whose share of the summed weights holds Choice, from 0 to 1; null when every weight is 0 */
    [[nodiscard]] static const struct FScatterMesh* PickMesh(const struct FRockScatterComponent& Settings, float Choice);

    /** A smooth value from 0 to 1 that changes over about Size centimeters, the same for the same Point and Seed */
    [[nodiscard]] static float ClumpNoise(FVector2 Point, float Size, int32 Seed);

    /** A value from 0 to 1 for the corner X, Y of the noise's grid */
    [[nodiscard]] static float HashCorner(int32 X, int32 Y, int32 Seed);

    /** The rotation that turns the up axis to Up, through the shorter arc */
    [[nodiscard]] static FQuat TurnUpTo(const FVector& Up);

private: // Variables
    /** How many meshes all scatters place together; unset keeps each scatter's own count */
    TOptional<int32> TotalCount;

    /** True once the meshes are placed in a game */
    bool bScattered = false;

    /** In an editor: the list of changes to scatters, keep-out areas, transforms and colliders, or IndexNone before the first update */
    int32 Changes = IndexNone;

    /** In an editor: the scatters of the last placing, to notice when one goes away */
    TArray<MEntity> KnownSources;

    /** In an editor: the keep-out areas and grounds of the last placing, whose change or loss places every scatter again */
    TArray<MEntity> KnownLimits;

    /** How far above and below the scatter the ray looks for the ground, in centimeters */
    static constexpr float RayReach = 100000.0f;

    /** How many tries each mesh gets to find a place before the scatter gives up, against slopes and keep-out areas */
    static constexpr int32 TriesPerMesh = 30;
};
