#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FGrayImage.h"
#include "Terrain/TerrainTypes.h"

// Where a scatter's meshes go over a terrain, worked out in the terrain's space. The terrain is
// cut into square cells, each the size that holds one mesh at the scatter's highest density; each
// cell gets one place at random, seeded by the cell alone, and keeps a mesh there as often as the
// density allows. So the same seed gives the same meshes wherever the terrain is, and a change in
// one place moves only the meshes near it
//
//     const FScatterPlacement Placed = FScatterRules::Place(Rocks, RocksInTerrain, Heights, Size, HeightRange, Clear, 1.0f);
class FScatterRules final
{
public: // Functions
    FScatterRules() = delete;

    /** The factor Rule gives the density where the ground is SlopeDegrees steep at Point, in the terrain's space; 0 outside its Range */
    [[nodiscard]] static float Evaluate(
        const struct FScatterRule& Rule, float SlopeDegrees, FVector2 Point, int32 Seed);

    /** The factors of every rule of Rules at Point, multiplied together; each noise rule takes its own seed from Seed and its place in the list */
    [[nodiscard]] static float GetFactor(
        TArrayView<const struct FScatterRule> Rules, float SlopeDegrees, FVector2 Point, int32 Seed);

    /** The most Rules can multiply the density by anywhere, at least 1 */
    [[nodiscard]] static float GetMaxBoost(TArrayView<const struct FScatterRule> Rules);

    /**
     * The meshes Settings places over the terrain of Heights, Size across, with the heights HeightRange, none over its holes.
     * Area is the scatter's entity in the terrain's space; Clear holds the Clear areas in the terrain's space; DensityScale
     * multiplies the density. The cells are never smaller than four million over its whole area allow
     */
    [[nodiscard]] static FScatterPlacement Place(const struct FScatterComponent& Settings, const FTransform& Area,
        const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, TArrayView<const FAreaCapsule> Clear,
        float DensityScale);

private: // Types
    /** The grid of square cells a scatter tries, by cell index on each axis */
    struct FCells
    {
        /** The side of a cell, in centimeters */
        float Size = 0.0f;

        /** The area of a cell, in square meters */
        float SquareMeters = 0.0f;

        /** The first and last cell index on X */
        int32 FirstX = 0;
        int32 LastX = 0;

        /** The first and last cell index on Y */
        int32 FirstY = 0;
        int32 LastY = 0;

        /** True when the cell limit made the cells larger than the density asks */
        bool bCapped = false;
    };

private: // Functions
    /** The cells that cover the rectangle Settings covers at Area, clipped to the terrain Size across; empty when nothing is left */
    [[nodiscard]] static TOptional<FCells> GetCells(
        const struct FScatterComponent& Settings, const FTransform& Area, FVector2 Size, float Density);

    /**
     * How much of the density is left at Point of the terrain of Heights: 0 off the terrain, over a hole, outside the
     * rectangle or in a Clear area; else the rim's, the areas' and the rules' factors. OutNormal is set to the ground's normal,
     * or to up where the factor is 0
     */
    [[nodiscard]] static float GetDensityFactor(const struct FScatterComponent& Settings, const FTransform& Area,
        const FGrayImage& Heights, FVector2 Size, FVector2 HeightRange, TArrayView<const FAreaCapsule> Clear,
        FVector2 Point, FVector& OutNormal);

    /** How much of the density the rectangle of Settings at Area leaves at Point: 0 outside it, thinning toward its rim when round */
    [[nodiscard]] static float GetRimFactor(
        const struct FScatterComponent& Settings, const FTransform& Area, FVector2 Point);

    /** The scale of a Mesh placed by Settings, from the random SizeAlpha from 0 to 1 and Shape from -1 to 1 on each axis */
    [[nodiscard]] static FVector GetScale(const struct FScatterComponent& Settings, const struct FScatterMesh& Mesh,
        float SizeAlpha, const FVector& Shape);

    /** The random seed of the cell X, Y of a scatter with Seed */
    [[nodiscard]] static uint64 CellSeed(int32 Seed, int32 X, int32 Y);

    /** The key of the cell X, Y: the same cell gives the same key */
    [[nodiscard]] static uint64 CellKey(int32 X, int32 Y);

    /** The kind of Settings whose share of the summed weights holds Choice, from 0 to 1; IndexNone when no kind has a mesh and a weight */
    [[nodiscard]] static int32 PickMesh(const struct FScatterComponent& Settings, float Choice);

    /** A smooth value from 0 to 1 that changes over about Size centimeters, the same for the same Point and Seed */
    [[nodiscard]] static float Noise(FVector2 Point, float Size, int32 Seed);

    /** A value from 0 to 1 for the corner X, Y of the noise's grid */
    [[nodiscard]] static float HashCorner(int32 X, int32 Y, int32 Seed);
};
