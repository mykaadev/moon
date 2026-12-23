#pragma once

#include "CoreMinimal.h"

// A point that a spline goes through
struct MSTRUCT(DisplayName("Spline Point")) FSplinePoint final
{
    /** Constructor */
    FSplinePoint() = default;

    /** Constructor */
    explicit FSplinePoint(const FVector& InLocation, float InWidth = 400.0f)
        : Location(InLocation)
        , Width(InWidth)
    {
    }

    /** Where it is, in the space of the entity */
    MPROPERTY(EditAnywhere, Units("cm"))
    FVector Location;

    /** How wide what follows the spline is here, such as a road or a river */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How wide a road or a river that follows the spline is here"))
    float Width = 400.0f;

    /** True when the spline turns sharply here, rather than in a bend */
    MPROPERTY(EditAnywhere, Tooltip("On: the spline turns sharply here. Off: it bends"))
    bool bCorner = false;

    /** True when both are the same point */
    [[nodiscard]] bool operator==(const FSplinePoint& Other) const = default;
};

// A smooth line through points: the course of a road, a river, a rail, a camera or a patrol. By itself it does nothing
struct MSTRUCT(DisplayName("Spline")) FSplineComponent final
{
    /** The points it goes through, in order */
    MPROPERTY(EditAnywhere)
    TArray<FSplinePoint> Points;

    /** True when it goes from the last point back to the first */
    MPROPERTY(EditAnywhere, Tooltip("The spline goes from its last point back to its first"))
    bool bClosed = false;

    /** True when both are the same line */
    [[nodiscard]] bool operator==(const FSplineComponent& Other) const = default;
};
