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
};
