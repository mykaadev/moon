#pragma once

#include "Core/CoreMinimal.h"

// A row of the Output Log whose message has line breaks, so its text goes on over the rows below
struct FOutputLogTallRow final
{
    /** The row */
    int32 Row = 0;

    /** The last row that its text can reach */
    int32 Last = 0;
};
