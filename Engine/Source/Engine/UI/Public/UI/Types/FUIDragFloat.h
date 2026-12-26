#pragma once

#include "Core/CoreMinimal.h"

// The limits and unit of a number field
struct FUIDragFloat final
{
    /** The smallest value, or the lowest float for no limit */
    float Min = -3.0e38f;

    /** The largest value, or the highest float for no limit */
    float Max = 3.0e38f;

    /** How much the value changes for each pixel the mouse moves */
    float Speed = 1.0f;

    /** The unit shown after the value, such as "cm/s" */
    FStringView Unit;

    /** Digits after the decimal point */
    int32 Decimals = 2;

    /** A color for the field's left edge, such as an axis's red, green or blue; transparent for none */
    FColor Edge = FColor::Transparent();
};
