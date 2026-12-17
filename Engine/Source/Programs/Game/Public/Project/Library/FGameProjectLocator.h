#pragma once

#include "CoreMinimal.h"

// Finds the project file that a game executable belongs to
class FGameProjectLocator final
{
public: // Functions
    FGameProjectLocator() = delete;

    /**
     * The -Project option when given; otherwise <ProjectName>.project two folders above the executable, which builds put in
     * <Project>/Binaries/<Configuration>. Without a ProjectName, the only .project file there
     */
    [[nodiscard]] static FString FindProjectFile(const class MCommandLine& CommandLine, FStringView ProjectName);
};
