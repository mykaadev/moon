#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"
#include "World/MSubsystem.h"

// Places the meshes of every Rock Scatter in the world, once, after the first physics step,
// when the ground's collider is there to rest them on. They become children of their scatter,
// without the keep-out areas, so a scene holds a few settings instead of thousands of rocks:
//
//     MRockScatter::RegisterComponents(Types);   // in the game's RegisterComponents
//     MRockScatter::AddTo(Application);          // in the game's OnStart
//
// -Rocks=N on the command line sets how many meshes all scatters place together, each
// keeping its share
class MRockScatter final : public MSubsystem
{
public: // Functions
    /** Registers the scatter's components with Types, so scenes save them and Details edits them */
    static void RegisterComponents(class MComponentRegistry& Types);

    /** Adds the scatter to the application's world, with the count from -Rocks=N when it is given */
    static void AddTo(class MApplication& Application);

    /** Constructor */
    explicit MRockScatter(TOptional<int32> InTotalCount);

    //~ Begin MSubsystem
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;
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

    /** True once the meshes are placed */
    bool bScattered = false;

    /** How far above and below the scatter the ray looks for the ground, in centimeters */
    static constexpr float RayReach = 100000.0f;

    /** How many tries each mesh gets to find a place before the scatter gives up, against slopes and keep-out areas */
    static constexpr int32 TriesPerMesh = 30;
};
