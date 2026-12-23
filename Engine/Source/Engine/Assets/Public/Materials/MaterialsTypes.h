#pragma once

#include "CoreMinimal.h"

// What a surface is made of, which says how light passes it
enum class EMaterialKind : uint8
{
    Solid, // Nothing shows through
    Glass, // What lies behind shows through, tinted by the color
    Water, // Waves, and what lies below fades into the color with depth
};

// What water looks like
struct MSTRUCT(DisplayName("Water Look")) FWaterLook final
{
    /** How deep one sees into it: at this depth about a third of the light of the ground is left */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"),
        Tooltip("How deep one sees into it. Small for a muddy river, large for a clear lake"))
    float Clearness = 300.0f;

    /** How high its largest waves are */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How high the largest waves are. They only tilt the surface"))
    float WaveHeight = 4.0f;

    /** How long its largest waves are; smaller ones ride on them */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How long the largest waves are. Smaller ones ride on them"))
    float WaveLength = 250.0f;

    /** How fast it flows along the texture's V, which is down a river */
    MPROPERTY(EditAnywhere, Units("cm/s"), Tooltip("How fast it flows down a river. 0 for a lake"))
    float Flow = 0.0f;

    /** How deep it is where foam at the shore ends; 0 for no foam */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"),
        Tooltip("Foam covers water less deep than this, and water that falls. 0 for no foam"))
    float Foam = 25.0f;

    /** True when both look the same */
    [[nodiscard]] bool operator==(const FWaterLook& Other) const = default;
};
