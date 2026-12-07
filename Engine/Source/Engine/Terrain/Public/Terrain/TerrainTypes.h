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

    /** True when both are the same capsule */
    [[nodiscard]] bool operator==(const FAreaCapsule& Other) const = default;
};

// What a scatter rule measures at each place
enum class EScatterRule : uint8
{
    Slope, // How steep the ground is, in degrees from flat
    Noise, // A smooth random value from 0 to 1 that changes over the rule's NoiseSize, for clumps with bare ground between
};

// One mesh a scatter places: which of its kinds, and where, in the terrain's space
struct FScatterPoint final
{
    /** The cell it came from, the same for the same place whatever else changes */
    uint64 Key = 0;

    /** Which of the scatter's meshes it is, by place in its list */
    int32 Mesh = 0;

    /** Where it stands, how it is turned and how large it is, in the terrain's space */
    FTransform Transform{};

    /** True when key, kind and transform all match Other's */
    [[nodiscard]] constexpr bool operator==(const FScatterPoint& Other) const = default;
};

// What one scatter places over a terrain, and how much work it took
struct FScatterPlacement final
{
    /** The meshes placed, sorted by key */
    TArray<FScatterPoint> Points{};

    /** How many cells were tried */
    int32 Candidates = 0;

    /** True when the cell limit made it place fewer meshes than its density asks */
    bool bCapped = false;
};
