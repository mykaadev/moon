#pragma once

#include "CoreMinimal.h"

// An area as a flat capsule in a terrain's space: a circle of Radius around Start, stretched to End
struct FAreaCapsule final
{
    /** The center of the round end at the area's entity, in centimeters */
    FVector2 Start{};

    /** The center of the other round end, in centimeters; Start again for a circle */
    FVector2 End{};

    /** The radius of the round ends, or half the strip's width, in centimeters */
    float Radius = 0.0f;

    /** True when both are the same capsule */
    [[nodiscard]] bool operator==(const FAreaCapsule& Other) const = default;
};
