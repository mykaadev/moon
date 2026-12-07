#pragma once

#include "CoreMinimal.h"

// A problem of the edit world, as a row shows it
struct FProblemView final
{
    /** Its place among the editor's problems, which Select and Fix take */
    int32 Index = 0;

    /** The entity's name */
    FString Name{};

    /** What is wrong */
    FString Detail{};

    /** The fix's label, or empty when there is none */
    FString FixLabel{};

    /** The fix's command line, or empty when there is none */
    FString FixLine{};
};
