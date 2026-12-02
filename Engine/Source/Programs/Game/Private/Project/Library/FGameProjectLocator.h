#pragma once

#include "CoreMinimal.h"
#include "Application/MApplication.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/MCommandLine.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Projects/Library/FProjects.h"

// Finds the project file that a game executable belongs to
class FGameProjectLocator final
{
public: // Functions
    FGameProjectLocator() = delete;

    /**
     * The -Project option when it is given. Otherwise <ProjectName>.project two folders
     * above the executable, because builds put it in <Project>/Binaries/<Configuration>
     */
    [[nodiscard]] static FString FindProjectFile(const MCommandLine& CommandLine, FStringView ProjectName);
};
