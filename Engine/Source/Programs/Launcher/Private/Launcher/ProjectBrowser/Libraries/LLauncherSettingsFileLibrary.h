#pragma once

#include "Core/CoreMinimal.h"
#include "Launcher/ProjectBrowser/Types/FLauncherSettings.h"

// Reads and writes the launcher's settings file, and keeps its list of recent projects
class LLauncherSettingsFileLibrary final
{
public: // Functions
    LLauncherSettingsFileLibrary() = delete;

    /** Reads the settings file; a missing or unreadable file gives defaults */
    [[nodiscard]] static FLauncherSettings Load(FStringView FilePath);

    /** Writes the settings file, and creates its directory when missing */
    static TResult<void> Save(const FLauncherSettings& Settings, FStringView FilePath);

    /** Puts ProjectFile at the top of the recent list, opened at OpenedAt seconds since 1970 */
    static void AddRecentProject(FLauncherSettings& Settings, FStringView ProjectFile, int64 OpenedAt);

    /** Removes ProjectFile from the recent list */
    static void RemoveRecentProject(FLauncherSettings& Settings, FStringView ProjectFile);
};
