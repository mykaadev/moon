#pragma once

#include "Core/CoreMinimal.h"

// What the launcher remembers between runs, read and written as a small TOML file
struct FLauncherSettings final
{
    /** The most recent projects that the list keeps */
    static constexpr int32 MaxRecentProjects = 12;

    /** .project files opened or created recently, most recent first */
    TArray<FString> RecentProjects;

    /** When each recent project was last opened or created, in seconds since 1970 */
    TMap<FString, int64> OpenedTimes;

    /** The folder last used for a new project */
    FString LastNewProjectFolder;

    /** The build configuration that projects are built with when they open */
    FString BuildConfiguration = "Development";
};
