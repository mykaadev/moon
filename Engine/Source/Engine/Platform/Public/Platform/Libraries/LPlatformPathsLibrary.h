#pragma once

#include "Core/CoreMinimal.h"

// Well-known directories of the running program and current user, as normalized UTF-8 paths
class LPlatformPathsLibrary final
{
public: // Functions
    LPlatformPathsLibrary() = delete;

    /** The directory that contains the running executable */
    [[nodiscard]] static FString GetExecutableDirectory();

    /** The full path of the running executable; empty when the system does not tell */
    [[nodiscard]] static FString GetExecutablePath();

    /** A per-user directory for the settings and saved data of ApplicationName. Created when missing */
    [[nodiscard]] static TResult<FString> GetUserDataDirectory(FStringView ApplicationName);

    /** The per-user directory that the programs of the engine share, for settings, layouts, traces and more. Created when missing */
    [[nodiscard]] static TResult<FString> GetEngineUserDirectory() { return GetUserDataDirectory("Engine"); }

    /** The home directory of the current user */
    [[nodiscard]] static FString GetHomeDirectory();

    /** The name of the operating system, such as "Linux" or "Windows" */
    [[nodiscard]] static FStringView GetPlatformName();

    /** The file name of the program BaseName here, such as "Game.exe" on Windows */
    [[nodiscard]] static FString GetExecutableFileName(FStringView BaseName);
};
