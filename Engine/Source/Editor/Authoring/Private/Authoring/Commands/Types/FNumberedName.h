#pragma once

#include "Core/CoreMinimal.h"

// A name taken apart at the number it ends with: "Rock 12" is the stem "Rock" and 12, and "Rock" alone counts as 1
struct FNumberedName final
{
    FNumberedName(FStringView Name, char Separator);

    /** What stands before the separator and the number, a part of the name it was made from */
    FStringView Stem;

    int32 Number = 1;
};
