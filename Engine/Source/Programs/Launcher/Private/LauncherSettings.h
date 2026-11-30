#pragma once

#include "CoreMinimal.h"

// What the launcher remembers between runs, stored as a small TOML file
struct FLauncherSettings final
{
public: // Functions
    /** Reads the settings file. A missing file gives default settings; an unreadable one gives default settings and a warning in the log */
    [[nodiscard]] static FLauncherSettings Load(FStringView FilePath);

    /** Writes the settings file, and creates its directory when missing */
    TResult<void> Save(FStringView FilePath) const;

    /** Puts ProjectFile at the top of the recent list, and drops the oldest entries beyond MaxRecentProjects */
    void AddRecentProject(FStringView ProjectFile);

    /** Removes ProjectFile from the recent list */
    void RemoveRecentProject(FStringView ProjectFile);

public: // Variables
    /** The most recent projects that the list keeps */
    static constexpr int32 MaxRecentProjects = 12;

    /** .project files opened or created recently, most recent first */
    TArray<FString> RecentProjects;

    /** The folder last used for a new project */
    FString LastNewProjectFolder;

    /** The build configuration that projects are built with when they open */
    FString BuildConfiguration = "Development";
};
