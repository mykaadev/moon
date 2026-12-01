#pragma once

#include "CoreMinimal.h"

// How to start a program
struct FProcessDesc final
{
    /** The program to run, then its arguments */
    TArray<FString> Arguments;

    /** The directory the program starts in. Empty means the current directory */
    FString WorkingDirectory;
};
