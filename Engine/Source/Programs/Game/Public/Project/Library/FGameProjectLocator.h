#pragma once

#include "CoreMinimal.h"

// Finds the project file that a game executable belongs to
class FGameProjectLocator final
{
public: // Functions
    FGameProjectLocator() = delete;

    /** Finds the project file: the -Project option, else the one beside the executable */
    [[nodiscard]] static FString FindProjectFile(const class MCommandLine& CommandLine, FStringView ProjectName);
};
