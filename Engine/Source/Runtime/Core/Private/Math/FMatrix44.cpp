#include "Math/FMatrix44.h"

#include <cmath>

FMatrix44 FMatrix44::FromTransform(const FTransform& Transform)
{
    // The columns are where the transform sends each axis, then the location
    const FVector Forward = Transform.TransformVector({1.0f, 0.0f, 0.0f});
    const FVector Right = Transform.TransformVector({0.0f, 1.0f, 0.0f});
    const FVector Up = Transform.TransformVector({0.0f, 0.0f, 1.0f});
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
    const FVector Forward = Rotation.RotateVector({1.0f, 0.0f, 0.0f});
    const FVector Right = Rotation.RotateVector({0.0f, 1.0f, 0.0f});
    const FVector Down = Rotation.RotateVector({0.0f, 0.0f, -1.0f});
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
    const float Focal = 1.0f / std::tan(VerticalFieldOfView * 0.5f);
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

void FMatrix44::TransformPoint(const FVector& Point, float (&OutClip)[4]) const
{
    for (int32 Row = 0; Row < 4; ++Row)
    {
        OutClip[Row] = M[0][Row] * Point.X + M[1][Row] * Point.Y + M[2][Row] * Point.Z + M[3][Row];
    }
}

FVector FMatrix44::TransformPoint(const FVector& Point) const
{
    float Out[4];
    TransformPoint(Point, Out);
    const float W = Out[3] != 0.0f ? Out[3] : 1.0f;
    return {Out[0] / W, Out[1] / W, Out[2] / W};
}
