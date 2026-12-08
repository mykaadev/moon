#pragma once

#include "CoreMinimal.h"

// Well-known directories of the running program and the current user. The paths are
// normalized UTF-8, with '/' separators and no trailing separator
class FPlatformPaths final
{
public: // Functions
    FPlatformPaths() = delete;

    /** The directory that contains the running executable */
    [[nodiscard]] static FString GetExecutableDirectory();

    /** The full path of the running executable, to start another copy of it; empty when the system does not tell */
    [[nodiscard]] static FString GetExecutablePath();

    /** A per-user directory for the settings and saved data of ApplicationName. Created when missing */
    [[nodiscard]] static TResult<FString> GetUserDataDirectory(FStringView ApplicationName);

    /** The home directory of the current user */
    [[nodiscard]] static FString GetHomeDirectory();

    /** The name of the operating system, such as "Linux" or "Windows" */
    [[nodiscard]] static FStringView GetPlatformName();

    /** The file name of the program BaseName on this system, such as "Game.exe" on Windows and "Game" elsewhere */
    [[nodiscard]] static FString GetExecutableFileName(FStringView BaseName);
};
