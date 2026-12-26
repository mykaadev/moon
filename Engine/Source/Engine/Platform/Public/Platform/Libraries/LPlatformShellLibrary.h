#pragma once

#include "Core/CoreMinimal.h"

// Hands files and web pages to the applications the user chose for them
class LPlatformShellLibrary final
{
public: // Functions
    LPlatformShellLibrary() = delete;

    /** Opens a web address, such as "https://example.com", in the default browser */
    static TResult<void> OpenUrl(FStringView Url);

    /** Opens a file or folder in the application the system uses for it */
    static TResult<void> OpenFile(FStringView Path);

    /** Makes a double click on Extension files start this program, for this user; Windows only */
    static TResult<void> OpenFilesWithThisProgram(FStringView Extension, FStringView Description, FStringView Option);

    /** True when the system has a program that opens Extension files; Windows only */
    [[nodiscard]] static bool HasProgramFor(FStringView Extension);

private: // Functions
    /** Sets the default value of a key of the current user's classes, which say how files open */
    static TResult<void> SetClassValue(FStringView Key, FStringView Value);
};
