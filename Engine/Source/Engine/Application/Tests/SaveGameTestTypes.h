#pragma once

#include "Core/CoreMinimal.h"

// A struct in a save, for tests only
struct MSTRUCT() FTestSavedItem final
{
    /** What it is */
    MPROPERTY()
    FString Name;

    /** How many there are */
    MPROPERTY()
    int32 Count = 0;
};

// A save with an array of structs, for tests only
struct MSTRUCT() FTestSave final
{
    /** A number */
    MPROPERTY()
    int32 Level = 1;

    /** A text with the name of a table of the file */
    MPROPERTY()
    FString SaveGame;

    /** Structs */
    MPROPERTY()
    TArray<FTestSavedItem> Items;
};

// A save of another type for tests only
struct MSTRUCT() FTestOtherSave final
{
    /** A number */
    MPROPERTY()
    int32 Level = 1;
};
