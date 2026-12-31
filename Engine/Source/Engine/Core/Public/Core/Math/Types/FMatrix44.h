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

// Here, as they run for each entity, bone and corner
inline FMatrix44 FMatrix44::operator*(const FMatrix44& Other) const
{
    // Row by row innermost, so that four rows are computed at once
    FMatrix44 Result;
    for (int32 Column = 0; Column < 4; ++Column)
    {
        float Sums[4] = {};
        for (int32 Index = 0; Index < 4; ++Index)
        {
            for (int32 Row = 0; Row < 4; ++Row)
            {
                Sums[Row] += M[Index][Row] * Other.M[Column][Index];
            }
        }
        for (int32 Row = 0; Row < 4; ++Row)
        {
            Result.M[Column][Row] = Sums[Row];
        }
    }
    return Result;
}

inline TStaticArray<float, 4> FMatrix44::TransformPointToClip(const FVector& Point) const
{
    TStaticArray<float, 4> Clip;
    for (int32 Row = 0; Row < 4; ++Row)
    {
        Clip[Row] = M[0][Row] * Point.X + M[1][Row] * Point.Y + M[2][Row] * Point.Z + M[3][Row];
    }
    return Clip;
}

inline FVector FMatrix44::TransformPoint(const FVector& Point) const
{
    const TStaticArray<float, 4> Out = TransformPointToClip(Point);
    const float W = Out[3] != 0.0f ? Out[3] : 1.0f;
    return FVector(Out[0] / W, Out[1] / W, Out[2] / W);
}
