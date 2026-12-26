#pragma once

#include "Core/Containers/Types/TStaticArray.h"
#include "Core/Math/Types/FPlane.h"
#include "Core/Math/Types/FTransform.h"
#include "Core/Math/Types/FVector.h"

// A 4x4 float matrix, M[Column][Row]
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

    /** World to view space, for an eye at Eye turned by Rotation */
    [[nodiscard]] static FMatrix44 View(const FVector& Eye, const FQuat& Rotation);

    /** View to clip space with perspective, no far plane */
    [[nodiscard]] static FMatrix44 Perspective(float VerticalFieldOfView, float Aspect, float Near);

    /** View to clip space without perspective: Width and Height of the view, depth from Near to Far */
    [[nodiscard]] static FMatrix44 Orthographic(float Width, float Height, float Near, float Far);

    /** This matrix applied after Other */
    [[nodiscard]] FMatrix44 operator*(const FMatrix44& Other) const;

    /** Point moved by the matrix, divided by its W */
    [[nodiscard]] FVector TransformPoint(const FVector& Point) const;

    /** Point moved by the matrix, before the divide: X, Y, Z and W */
    [[nodiscard]] TStaticArray<float, 4> TransformPointToClip(const FVector& Point) const;

    /** The inverse of a matrix that only turns, scales and moves */
    [[nodiscard]] FMatrix44 GetAffineInverse() const;

    /** The determinant of the turn and scale */
    [[nodiscard]] float GetDeterminant3() const;

    /** Turns normals as this matrix turns surfaces; normalize what it gives */
    [[nodiscard]] FMatrix44 GetNormalMatrix() const;

    /** The first three entries of the column Column: an axis, or the location for 3 */
    [[nodiscard]] FVector GetColumn(int32 Column) const { return FVector(M[Column][0], M[Column][1], M[Column][2]); }

    /** The six planes of what this view projection sees, facing in */
    [[nodiscard]] TStaticArray<FPlane, 6> GetViewPlanes() const;

public: // Variables
    /** The entries: M[Column][Row] */
    float M[4][4] = {};
};
