#pragma once

#include "CoreMinimal.h"
#include "ProjectBrowser/Data/FLauncherSettings.h"

// Reads and writes the launcher's settings file, and keeps its list of recent projects
class FLauncherSettingsFile final
{
public: // Functions
    FLauncherSettingsFile() = delete;

    /** Reads the settings file. A missing file gives default settings; an unreadable one gives default settings and a warning in the log */
    [[nodiscard]] static FLauncherSettings Load(FStringView FilePath);

    /** Writes the settings file, and creates its directory when missing */
    static TResult<void> Save(const FLauncherSettings& Settings, FStringView FilePath);

    /** Puts ProjectFile at the top of the recent list, opened at OpenedAt seconds since 1970, and drops the oldest entries beyond MaxRecentProjects */
    static void AddRecentProject(FLauncherSettings& Settings, FStringView ProjectFile, int64 OpenedAt);

    /** Removes ProjectFile from the recent list */
    static void RemoveRecentProject(FLauncherSettings& Settings, FStringView ProjectFile);
};
