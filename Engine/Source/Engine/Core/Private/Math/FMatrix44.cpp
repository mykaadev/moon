#include "Math/FMatrix44.h"

#include "Math/Library/FMath.h"

FMatrix44 FMatrix44::FromTransform(const FTransform& Transform)
{
    // The columns are where the transform sends each axis, then the location
    const FVector Forward = Transform.TransformVector(FVector(1.0f, 0.0f, 0.0f));
    const FVector Right = Transform.TransformVector(FVector(0.0f, 1.0f, 0.0f));
    const FVector Up = Transform.TransformVector(FVector(0.0f, 0.0f, 1.0f));
    FMatrix44 Result;
    Result.M[0][0] = Forward.X;
    Result.M[0][1] = Forward.Y;
    Result.M[0][2] = Forward.Z;
    Result.M[1][0] = Right.X;
    Result.M[1][1] = Right.Y;
    Result.M[1][2] = Right.Z;
    Result.M[2][0] = Up.X;
    Result.M[2][1] = Up.Y;
    Result.M[2][2] = Up.Z;
    Result.M[3][0] = Transform.Location.X;
    Result.M[3][1] = Transform.Location.Y;
    Result.M[3][2] = Transform.Location.Z;
    Result.M[3][3] = 1.0f;
    return Result;
}

FMatrix44 FMatrix44::View(const FVector& Eye, const FQuat& Rotation)
{
    // Each view axis is a row: right becomes X, down becomes Y, forward becomes Z
    const FVector Forward = Rotation.RotateVector(FVector(1.0f, 0.0f, 0.0f));
    const FVector Right = Rotation.RotateVector(FVector(0.0f, 1.0f, 0.0f));
    const FVector Down = Rotation.RotateVector(FVector(0.0f, 0.0f, -1.0f));
    const FVector Rows[3] = {Right, Down, Forward};
    FMatrix44 Result;
    for (int32 Row = 0; Row < 3; ++Row)
    {
        Result.M[0][Row] = Rows[Row].X;
        Result.M[1][Row] = Rows[Row].Y;
        Result.M[2][Row] = Rows[Row].Z;
        Result.M[3][Row] = -(Rows[Row].X * Eye.X + Rows[Row].Y * Eye.Y + Rows[Row].Z * Eye.Z);
    }
    Result.M[3][3] = 1.0f;
    return Result;
}

FMatrix44 FMatrix44::Perspective(float VerticalFieldOfView, float Aspect, float Near)
{
    // W is the distance; depth is Near over the distance, so 1 at the near plane and 0 at infinity
    const float Focal = 1.0f / FMath::Tan(VerticalFieldOfView * 0.5f);
    FMatrix44 Result;
    Result.M[0][0] = Focal / Aspect;
    Result.M[1][1] = Focal;
    Result.M[3][2] = Near;
    Result.M[2][3] = 1.0f;
    return Result;
}

FMatrix44 FMatrix44::Orthographic(float Width, float Height, float Near, float Far)
{
    FMatrix44 Result;
    Result.M[0][0] = 2.0f / Width;
    Result.M[1][1] = 2.0f / Height;
    Result.M[2][2] = -1.0f / (Far - Near);
    Result.M[3][2] = Far / (Far - Near);
    Result.M[3][3] = 1.0f;
    return Result;
}

FMatrix44 FMatrix44::operator*(const FMatrix44& Other) const
{
    FMatrix44 Result;
    for (int32 Column = 0; Column < 4; ++Column)
    {
        for (int32 Row = 0; Row < 4; ++Row)
        {
            float Sum = 0.0f;
            for (int32 Index = 0; Index < 4; ++Index)
            {
                Sum += M[Index][Row] * Other.M[Column][Index];
            }
            Result.M[Column][Row] = Sum;
        }
    }
    return Result;
}

TStaticArray<float, 4> FMatrix44::TransformPointToClip(const FVector& Point) const
{
    TStaticArray<float, 4> Clip;
    for (int32 Row = 0; Row < 4; ++Row)
    {
        Clip[Row] = M[0][Row] * Point.X + M[1][Row] * Point.Y + M[2][Row] * Point.Z + M[3][Row];
    }
    return Clip;
}

TStaticArray<FPlane, 6> FMatrix44::GetViewPlanes() const
{
    // Left, right, top, bottom and near are the last row plus or minus another;
    // far is the depth row alone, as depth is reversed
    static constexpr float Signs[6] = {1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 0.0f};
    static constexpr int32 Rows[6] = {0, 0, 1, 1, 2, 2};
    TStaticArray<FPlane, 6> Planes;
    for (int32 Plane = 0; Plane < 6; ++Plane)
    {
        float Values[4];
        for (int32 Column = 0; Column < 4; ++Column)
        {
            Values[Column] = Plane == 5 ? M[Column][2] : M[Column][3] + Signs[Plane] * M[Column][Rows[Plane]];
        }
        const FVector Normal = FVector(Values[0], Values[1], Values[2]);
        const float Length = FMath::Max(Normal.Length(), 1e-20f);
        Planes[Plane] = FPlane(Normal / Length, Values[3] / Length);
    }
    return Planes;
}

FVector FMatrix44::TransformPoint(const FVector& Point) const
{
    const TStaticArray<float, 4> Out = TransformPointToClip(Point);
    const float W = Out[3] != 0.0f ? Out[3] : 1.0f;
    return FVector(Out[0] / W, Out[1] / W, Out[2] / W);
}

FMatrix44 FMatrix44::GetAffineInverse() const
{
    // The turn and scale is the normal matrix turned over and divided by the determinant's size;
    // the location then moves back through it
    const FMatrix44 Normal = GetNormalMatrix();
    const float Size = FMath::Abs(GetDeterminant3());
    const float Scale = Size > 1.0e-20f ? 1.0f / Size : 0.0f;
    FMatrix44 Result;
    for (int32 Row = 0; Row < 3; ++Row)
    {
        for (int32 Column = 0; Column < 3; ++Column)
        {
            Result.M[Column][Row] = Normal.M[Row][Column] * Scale;
        }
    }
    for (int32 Row = 0; Row < 3; ++Row)
    {
        Result.M[3][Row] = -(Result.M[0][Row] * M[3][0] + Result.M[1][Row] * M[3][1] + Result.M[2][Row] * M[3][2]);
    }
    Result.M[3][3] = 1.0f;
    return Result;
}

float FMatrix44::GetDeterminant3() const
{
    return FVector::DotProduct(GetColumn(0), FVector::CrossProduct(GetColumn(1), GetColumn(2)));
}

FMatrix44 FMatrix44::GetNormalMatrix() const
{
    // Each column is the cross product of the other two axes, turned around when the matrix mirrors
    const FVector Axes[3] = {GetColumn(0), GetColumn(1), GetColumn(2)};
    const float Sign = GetDeterminant3() < 0.0f ? -1.0f : 1.0f;
    FMatrix44 Result;
    for (int32 Column = 0; Column < 3; ++Column)
    {
        const FVector Cofactor = FVector::CrossProduct(Axes[(Column + 1) % 3], Axes[(Column + 2) % 3]) * Sign;
        Result.M[Column][0] = Cofactor.X;
        Result.M[Column][1] = Cofactor.Y;
        Result.M[Column][2] = Cofactor.Z;
    }
    Result.M[3][3] = 1.0f;
    return Result;
}
