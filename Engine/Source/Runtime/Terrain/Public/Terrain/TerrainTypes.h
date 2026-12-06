#pragma once

#include "CoreMinimal.h"

// What an area does to the ground around it
enum class EAreaUse : uint8
{
    Clear, // Every scatter thins out toward it and leaves it empty, such as a base's cleared ground or a road
    Hole,  // The terrain it hangs from has no ground inside it, such as a cave mouth
};

// An area as a flat capsule in a terrain's space: a circle of Radius around Start, stretched to End
struct FAreaCapsule final
{
    /** The center of the round end at the area's entity, in centimeters */
    FVector2 Start{};

    /** The center of the other round end, in centimeters; Start again for a circle */
    FVector2 End{};

    /** The radius of the round ends, or half the strip's width, in centimeters */
    float Radius = 0.0f;

    /** How far past its edge a scatter thins back to its full density, in centimeters; 0 for a sharp edge */
    float Falloff = 0.0f;
};
