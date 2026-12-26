#pragma once

#include "Core/CoreMinimal.h"
#include "World/Splines/Types/FSplinePoint.h"

// A smooth line through points: the course of a road, a river, a rail, a camera or a patrol. By itself it does nothing
struct MSTRUCT(DisplayName("Spline")) CSplineComponent final
{
    /** The points it goes through, in order */
    MPROPERTY(EditAnywhere)
    TArray<FSplinePoint> Points;

    /** True when it goes from the last point back to the first */
    MPROPERTY(EditAnywhere, Tooltip("The spline goes from its last point back to its first"))
    bool bClosed = false;

    /** True when both are the same line */
    [[nodiscard]] bool operator==(const CSplineComponent& Other) const = default;
};
