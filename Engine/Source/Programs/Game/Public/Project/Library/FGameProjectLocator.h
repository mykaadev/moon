#pragma once

#include "CoreMinimal.h"

// Finds the project file that a game executable belongs to
class FGameProjectLocator final
{
public: // Functions
    FGameProjectLocator() = delete;

    /**
     * The -Project option when given; otherwise the .project file beside the executable, as in a shared game; otherwise
     * <ProjectName>.project two folders above it, as builds put programs in <Project>/Binaries/<Configuration>. Without a
     * ProjectName, the only .project file there
     */
    [[nodiscard]] static FString FindProjectFile(const class MCommandLine& CommandLine, FStringView ProjectName);
};
