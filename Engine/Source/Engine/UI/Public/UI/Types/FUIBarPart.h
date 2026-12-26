#pragma once

#include "Core/CoreMinimal.h"

// One part of a bar that shows what a whole is made of
struct FUIBarPart final
{
    /** How much of the whole it is, in the unit of the other parts */
    float Amount = 0.0f;

    /** Its color */
    FColor Color;
};
