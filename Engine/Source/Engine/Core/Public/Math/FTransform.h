#pragma once

#include "Math/FQuat.h"
#include "Math/FVector.h"
#include "Reflection/PropertyMarkers.h"

// Where something is, how it is turned and how large it is: scale first, then rotation,
// then location. Relative to a parent, or to the world when there is no parent
struct FTransform final
{
public: // Functions
    /** No change: the origin, no rotation, scale 1 */
    [[nodiscard]] static constexpr FTransform Identity() { return {}; }

    /** Position moved from this transform's space into the space it is relative to */
    [[nodiscard]] FVector TransformPosition(const FVector& Position) const;

    /** Direction turned and scaled from this transform's space, without the location */
    [[nodiscard]] FVector TransformVector(const FVector& Vector) const;

    /** Position moved from the space this transform is relative to into this transform's space: the inverse of TransformPosition */
    [[nodiscard]] FVector InverseTransformPosition(const FVector& Position) const;

    /** The box around the box from Min to Max moved from this transform's space, given in OutMin and OutMax */
    void TransformBox(const FVector& Min, const FVector& Max, FVector& OutMin, FVector& OutMax) const;

    /** This transform, relative to Parent, made relative to Parent's own space: a child's local transform times its parent's world transform gives its world transform */
    [[nodiscard]] FTransform operator*(const FTransform& Parent) const;

    /** This transform as seen from Other: the local transform that, times Other, gives this one */
    [[nodiscard]] FTransform GetRelativeTo(const FTransform& Other) const;

    /** The transform Alpha of the way from A to B: locations and scales blend in a line, rotations along the shorter arc */
    [[nodiscard]] static FTransform Blend(const FTransform& A, const FTransform& B, float Alpha);

    /** True when location, rotation and scale each match Other's within Tolerance */
    [[nodiscard]] bool Equals(const FTransform& Other, float Tolerance = FMath::Tolerance) const;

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
