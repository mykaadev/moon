#pragma once

#include "Core/CoreMinimal.h"
#include "Terrain/Types/FTerrainGround.h"
#include "Terrain/Types/TerrainTypes.h"

// Questions about the surface of a terrain, in the terrain's space
class LTerrainSurfaceLibrary final
{
public: // Functions
    LTerrainSurfaceLibrary() = delete;

    /** Sets Ground's samples to those of its sculpt or its image, or to Resolution a side when it has neither */
    static void SetGrid(FTerrainGround& Ground, int32 Resolution);

    /** True when Ground has samples and sizes that make a surface */
    [[nodiscard]] static bool IsValid(const FTerrainGround& Ground);

    /** How far apart neighboring columns (X) and neighboring rows (Y) of samples lie, in centimeters */
    [[nodiscard]] static FVector2 GetCellSize(const FTerrainGround& Ground);

    /** The place of the sample at Column and Row before the sculpt moves it */
    [[nodiscard]] static FVector GetBasePoint(const FTerrainGround& Ground, int32 Column, int32 Row);

    /** The place of the sample at Column and Row, each clamped to the grid */
    [[nodiscard]] static FVector GetPoint(const FTerrainGround& Ground, int32 Column, int32 Row);

    /** The direction the surface faces at the sample at Column and Row */
    [[nodiscard]] static FVector GetNormal(const FTerrainGround& Ground, int32 Column, int32 Row);

    /** True when the square between the sample at Column and Row and the next ones is a hole */
    [[nodiscard]] static bool IsHole(const FTerrainGround& Ground, int32 Column, int32 Row);

    /** The surface's height at Point, in centimeters; what the sculpt moves sideways is left out */
    [[nodiscard]] static float SampleHeight(const FTerrainGround& Ground, FVector2 Point);

    /** The samples whose places may lie within Radius of Center, seen from above */
    [[nodiscard]] static FTerrainRect FindRect(const FTerrainGround& Ground, const FVector& Center, float Radius);

    /** Point as a column and a row with fractions, not clamped */
    [[nodiscard]] static FVector2 ToGrid(const FTerrainGround& Ground, FVector2 Point);

    /** The distance, in lengths of Direction, to the first ground on the line from Start; holes let it through */
    [[nodiscard]] static TOptional<float> Raycast(
        const FTerrainGround& Ground, const FVector& Start, const FVector& Direction, float MaxDistance);

    /** One byte for each square between samples, 1 when its middle lies inside an area; empty when none does */
    [[nodiscard]] static TArray<uint8> MakeHoles(const FTerrainGround& Ground, TArrayView<const FAreaCapsule> Areas);

    /** The value at Fraction across a square from its four corners, on the triangle that holds it */
    template <typename ValueType>
    [[nodiscard]] static ValueType Interpolate(const ValueType& TopLeft, const ValueType& TopRight,
        const ValueType& BottomLeft, const ValueType& BottomRight, FVector2 Fraction)
    {
        if (Fraction.X + Fraction.Y <= 1.0f)
        {
            return TopLeft + (TopRight - TopLeft) * Fraction.X + (BottomLeft - TopLeft) * Fraction.Y;
        }
        return BottomRight + (BottomLeft - BottomRight) * (1.0f - Fraction.X)
            + (TopRight - BottomRight) * (1.0f - Fraction.Y);
    }

private: // Functions
    /** The height of the image, or of flat ground, at the sample at Column and Row, in centimeters */
    [[nodiscard]] static float GetBaseHeight(const FTerrainGround& Ground, int32 Column, int32 Row);

    /** Moves Nearest to where the line first meets the squares between the samples of Rect, when that is nearer */
    static void RaycastBlock(const FTerrainGround& Ground, const FTerrainRect& Rect, const FVector& Start,
        const FVector& Direction, float& Nearest);

    /** Moves Nearest to where the line meets the triangle A, B, C from either side, when that is nearer */
    static void RaycastTriangle(const FVector& A, const FVector& B, const FVector& C, const FVector& Start,
        const FVector& Direction, float& Nearest);
};
