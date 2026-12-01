#pragma once

#include "CoreMinimal.h"

// A problem as the Problems panel shows it. The panel keeps no state of its own: the problems
// are the editor's, found again as the world changes
struct FProblemView final
{
    /** Its place among the editor's problems, which Select and Fix take */
    int32 Index = 0;

    /** The entity's name, and what is wrong */
    FString Name{};
    FString Detail{};

    /** The fix's label and command line, or empty when there is none */
    FString FixLabel{};
    FString FixLine{};
};
