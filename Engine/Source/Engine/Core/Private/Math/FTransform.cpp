#include "Math/FTransform.h"

// Component-wise helpers for scales
class FTransformMath final
{
public: // Functions
    FTransformMath() = delete;

    /** A times B, component by component */
    [[nodiscard]] static constexpr FVector Multiply(const FVector& A, const FVector& B) { return {A.X * B.X, A.Y * B.Y, A.Z * B.Z}; }

    /** A divided by B, component by component; a zero in B gives zero */
    [[nodiscard]] static constexpr FVector Divide(const FVector& A, const FVector& B)
    {
        return {B.X != 0.0f ? A.X / B.X : 0.0f, B.Y != 0.0f ? A.Y / B.Y : 0.0f, B.Z != 0.0f ? A.Z / B.Z : 0.0f};
    }
};

FVector FTransform::TransformPosition(const FVector& Position) const
{
    return Rotation.RotateVector(FTransformMath::Multiply(Position, Scale)) + Location;
}

FVector FTransform::TransformVector(const FVector& Vector) const
{
    return Rotation.RotateVector(FTransformMath::Multiply(Vector, Scale));
}

void FTransform::TransformBox(const FVector& Min, const FVector& Max, FVector& OutMin, FVector& OutMax) const
{
    OutMin = TransformPosition(Min);
    OutMax = OutMin;
    for (int32 Corner = 1; Corner < 8; ++Corner)
    {
        const FVector Point = TransformPosition({(Corner & 1) != 0 ? Max.X : Min.X, (Corner & 2) != 0 ? Max.Y : Min.Y, (Corner & 4) != 0 ? Max.Z : Min.Z});
        OutMin = FVector::Min(OutMin, Point);
        OutMax = FVector::Max(OutMax, Point);
    }
}

FTransform FTransform::operator*(const FTransform& Parent) const
{
    FTransform Result;
    Result.Rotation = Parent.Rotation * Rotation;
    Result.Scale = FTransformMath::Multiply(Scale, Parent.Scale);
    Result.Location = Parent.TransformPosition(Location);
    return Result;
}

FTransform FTransform::GetRelativeTo(const FTransform& Other) const
{
    const FQuat InverseRotation = Other.Rotation.Inverse();
    FTransform Result;
    Result.Rotation = InverseRotation * Rotation;
    Result.Scale = FTransformMath::Divide(Scale, Other.Scale);
    Result.Location = FTransformMath::Divide(InverseRotation.RotateVector(Location - Other.Location), Other.Scale);
    return Result;
}

FTransform FTransform::Blend(const FTransform& A, const FTransform& B, float Alpha)
{
    FTransform Result;
    Result.Location = A.Location + (B.Location - A.Location) * Alpha;
    Result.Rotation = FQuat::Slerp(A.Rotation, B.Rotation, Alpha);
    Result.Scale = A.Scale + (B.Scale - A.Scale) * Alpha;
    return Result;
}

bool FTransform::Equals(const FTransform& Other, float Tolerance) const
{
    return Location.Equals(Other.Location, Tolerance) && Rotation.Equals(Other.Rotation, Tolerance) && Scale.Equals(Other.Scale, Tolerance);
}
