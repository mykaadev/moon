#pragma once

#include "Core/CoreMinimal.h"

// The header of a save file: the type of the struct it holds, and the file layout's version
struct MSTRUCT() FSaveGameHeader final
{
    MPROPERTY()
    FString Type;

    MPROPERTY()
    int32 Format = 0;
};
