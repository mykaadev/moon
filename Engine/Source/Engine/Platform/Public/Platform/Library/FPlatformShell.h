#pragma once

#include "CoreMinimal.h"

// Hands files and web pages to the applications the user chose for them
//
//     (void)FPlatformShell::OpenFile(FPath::Combine(EngineDirectory, "Docs/README.md"));
class FPlatformShell final
{
public: // Functions
    FPlatformShell() = delete;

    /** Opens a web address, such as "https://example.com", in the default browser */
    static TResult<void> OpenUrl(FStringView Url);

    /** Opens a file or folder in the application the system uses for it */
    static TResult<void> OpenFile(FStringView Path);

    /**
     * Makes a double click on a file with Extension start this program with -Option=<file>, for the current user only.
     * Description names such files for people. Does nothing on other systems than Windows
     */
    static TResult<void> OpenFilesWithThisProgram(FStringView Extension, FStringView Description, FStringView Option);

private: // Functions
    /** Sets the default value of a key of the current user's classes, which say how files open */
    static TResult<void> SetClassValue(FStringView Key, FStringView Value);
};
