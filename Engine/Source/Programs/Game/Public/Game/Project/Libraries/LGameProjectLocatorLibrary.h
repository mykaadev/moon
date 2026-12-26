#pragma once

#include "Core/CoreMinimal.h"

// Finds the project file that a game executable belongs to
class LGameProjectLocatorLibrary final
{
public: // Functions
    LGameProjectLocatorLibrary() = delete;

    /** Finds the project file: the -Project option, else the one beside the executable */
    [[nodiscard]] static FString FindProjectFile(const class FCommandLine& CommandLine, FStringView ProjectName);
};
