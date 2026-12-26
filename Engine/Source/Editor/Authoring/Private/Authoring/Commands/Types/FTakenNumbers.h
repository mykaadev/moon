#pragma once

#include "Core/CoreMinimal.h"

// Numbers of one stem that are all taken, so that a search goes past them in one step. None of them may get free meanwhile
struct FTakenNumbers final
{
    /** The first number from From on that is neither known here nor taken as IsTaken says; it counts as taken from then on */
    [[nodiscard]] int32 Take(int32 From, const TFunction<bool(int32)>& IsTaken);

private:
    /** The first known one */
    int32 First = 0;

    /** The last known one; before First while there is none */
    int32 Last = -1;
};
