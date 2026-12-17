#pragma once

#include "Containers/TStaticArray.h"
#include "Math/FPlane.h"
#include "Math/FTransform.h"
#include "Math/FVector.h"

// A 4x4 matrix of floats that moves points between spaces, as the GPU reads it. A point is a
// column that the matrix multiplies from the left; M[Column][Row], stored column by column.
// View space looks along +Z with +X right and +Y down; depth is reversed: 1 at the near plane,
// falling toward 0 far away
struct FMatrix44 final
{
public: // Functions
    /** No change */
    [[nodiscard]] static constexpr FMatrix44 Identity()
    {
        FMatrix44 Result;
        for (int32 Index = 0; Index < 4; ++Index)
        {
            Result.M[Index][Index] = 1.0f;
        }
        return Result;
    }

    /** Transform as a matrix: scale, then rotation, then location */
    [[nodiscard]] static FMatrix44 FromTransform(const FTransform& Transform);

    /** World to view space, for an eye at Eye turned by Rotation; the eye looks along its forward axis, X */
    [[nodiscard]] static FMatrix44 View(const FVector& Eye, const FQuat& Rotation);

    /** View to clip space with perspective: field of view in radians, Aspect as width over height, no far plane */
    [[nodiscard]] static FMatrix44 Perspective(float VerticalFieldOfView, float Aspect, float Near);

    /** View to clip space without perspective: Width and Height of the view, depth from Near to Far */
    [[nodiscard]] static FMatrix44 Orthographic(float Width, float Height, float Near, float Far);

    /** This matrix applied after Other */
    [[nodiscard]] FMatrix44 operator*(const FMatrix44& Other) const;

    /** Point moved by the matrix, divided by its W */
    [[nodiscard]] FVector TransformPoint(const FVector& Point) const;

    /** Point moved by the matrix, before the divide: X, Y, Z and W */
    [[nodiscard]] TStaticArray<float, 4> TransformPointToClip(const FVector& Point) const;

    /** The inverse of a matrix that only turns, scales and moves; all zeros but the last for one that flattens space */
    [[nodiscard]] FMatrix44 GetAffineInverse() const;

    /** The determinant of the turn and scale: below zero for a matrix that mirrors, zero for one that flattens */
    [[nodiscard]] float GetDeterminant3() const;

    /**
     * Turns normals the way this matrix turns surfaces: the inverse transpose of its turn and scale, times the
     * determinant's size so a flattening matrix still gives directions; normalize what it gives
     */
    [[nodiscard]] FMatrix44 GetNormalMatrix() const;

    /** The first three entries of the column Column: an axis, or the location for 3 */
    [[nodiscard]] FVector GetColumn(int32 Column) const { return FVector(M[Column][0], M[Column][1], M[Column][2]); }

    /** The six planes of what this view projection sees, facing in: a point is inside when no plane puts it below 0 */
    [[nodiscard]] TStaticArray<FPlane, 6> GetViewPlanes() const;

public: // Variables
    /** The entries: M[Column][Row] */
    float M[4][4] = {};
};
