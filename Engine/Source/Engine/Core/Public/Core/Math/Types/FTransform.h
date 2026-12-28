#pragma once

#include "Core/Math/Types/FQuat.h"
#include "Core/Math/Types/FVector.h"
#include "Core/Reflection/Types/PropertyMarkers.h"

// Scale, then rotation, then location; relative to a parent, or the world without one
struct FTransform final
{
public: // Functions
    /** No change: the origin, no rotation, scale 1 */
    [[nodiscard]] static constexpr FTransform Identity() { return {}; }

    /** Position moved from this transform's space into the space it is relative to */
    [[nodiscard]] FVector TransformPosition(const FVector& Position) const;

    /** Direction turned and scaled from this transform's space, without the location */
    [[nodiscard]] FVector TransformVector(const FVector& Vector) const;

    /** Moves Position from the relative space into this transform's space */
    [[nodiscard]] FVector InverseTransformPosition(const FVector& Position) const;

    /** The box around the box from Min to Max moved from this space */
    void TransformBox(const FVector& Min, const FVector& Max, FVector& OutMin, FVector& OutMax) const;

    /** This transform, relative to Parent, made relative to Parent's own space */
    [[nodiscard]] FTransform operator*(const FTransform& Parent) const;

    /** This transform as seen from Other: the local transform that, times Other, gives this one */
    [[nodiscard]] FTransform GetRelativeTo(const FTransform& Other) const;

    /** The transform Alpha of the way from A to B */
    [[nodiscard]] static FTransform Blend(const FTransform& A, const FTransform& B, float Alpha);

    /** True when location, rotation and scale each match Other's within Tolerance */
    [[nodiscard]] bool Equals(const FTransform& Other, float Tolerance = LMathLibrary::Tolerance) const;

    /** True when location, rotation and scale each match Other's exactly */
    [[nodiscard]] constexpr bool operator==(const FTransform& Other) const = default;

public: // Variables
    /** The location, in centimeters */
    MPROPERTY(EditAnywhere)
    FVector Location;

    /** The rotation */
    MPROPERTY(EditAnywhere)
    FQuat Rotation;

    /** The scale along each axis */
    MPROPERTY(EditAnywhere)
    FVector Scale = FVector::One();
};

// Here, as they run for each entity, bone and corner
inline FVector FTransform::TransformPosition(const FVector& Position) const
{
    return Rotation.RotateVector(Position * Scale) + Location;
}

inline FVector FTransform::TransformVector(const FVector& Vector) const
{
    return Rotation.RotateVector(Vector * Scale);
}

inline FTransform FTransform::operator*(const FTransform& Parent) const
{
    FTransform Result;
    Result.Rotation = Parent.Rotation * Rotation;
    Result.Scale = Scale * Parent.Scale;
    Result.Location = Parent.TransformPosition(Location);
    return Result;
}
