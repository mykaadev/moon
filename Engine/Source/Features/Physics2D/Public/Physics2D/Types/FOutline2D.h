#pragma once

#include "Core/CoreMinimal.h"

// One straight side of an outline, in centimeters from its entity. What is solid lies to the left on the way from From to To
struct FOutlineSide2D final
{
    /** Where it starts and ends */
    FVector2 From;
    FVector2 To;

    /** Where the side before it starts and the one after it ends, so that nothing trips where two meet */
    FVector2 Before;
    FVector2 After;

    /** True to stop only what comes from above in the picture */
    bool bOneWay = false;

    /** True when both are the same side */
    [[nodiscard]] bool operator==(const FOutlineSide2D& Other) const = default;
};

// A piece of an outline, which is never changed: another one takes its place
struct FOutline2D final
{
    /** Its sides, in any order */
    TArray<FOutlineSide2D> Sides;

    /** The box around them, in centimeters from the entity */
    FVector2 Min;
    FVector2 Max;

    /** True when both have the same sides, in the same order */
    [[nodiscard]] bool operator==(const FOutline2D& Other) const = default;
};
