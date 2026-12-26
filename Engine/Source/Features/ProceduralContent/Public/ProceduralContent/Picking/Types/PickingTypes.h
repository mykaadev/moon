#pragma once

#include "Core/CoreMinimal.h"

// A stretch of one parameter, such as temperature or height, from Min to Max
struct FParameterRange final
{
    /** The lowest value inside the stretch */
    MPROPERTY(EditAnywhere)
    float Min = -1.0f;

    /** The highest value inside the stretch */
    MPROPERTY(EditAnywhere)
    float Max = 1.0f;
};

// Where one choice belongs among several parameters, such as a biome among temperature, wetness and height: a stretch
// of each, in the order that the caller gives its values. A place outside them is as far from the choice as the gaps
struct FParameterChoice final
{
    /** The stretch of each parameter, in the caller's order; a parameter without one takes any value */
    MPROPERTY(EditAnywhere)
    TArray<FParameterRange> Ranges;

    /** How far the choice stands from every place, even inside its stretches: more makes it rarer where it borders others */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Offset = 0.0f;
};

// One choice near a place and its share of it
struct FPickWeight final
{
    /** The choice, an index into the choices given */
    int32 Index = IndexNone;

    /** Its share of the place, from 0 to 1; the shares of one place add up to 1 */
    float Weight = 0.0f;
};
