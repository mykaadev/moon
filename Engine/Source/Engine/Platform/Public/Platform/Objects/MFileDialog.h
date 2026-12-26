#pragma once

#include "Core/CoreMinimal.h"

// A non-blocking native file or folder dialog; must stay alive until it closes
class MFileDialog final
{
public: // Functions
    /** Constructor */
    MFileDialog();

    /** Destructor */
    ~MFileDialog();

    MFileDialog(const MFileDialog&) = delete;
    MFileDialog& operator=(const MFileDialog&) = delete;

    /** Asks over Window for one file; FilterPattern lists extensions without dots, with ; between */
    void OpenFile(const class MWindow& Window, FStringView FilterName, FStringView FilterPattern, FStringView DefaultLocation = {});

    /** Asks, over Window, for one or more existing files, which TakeResults gives */
    void OpenFiles(const class MWindow& Window, FStringView FilterName, FStringView FilterPattern);

    /** Asks, over Window, for one existing folder */
    void OpenFolder(const class MWindow& Window, FStringView DefaultLocation = {});

    /** True while the dialog is on screen */
    [[nodiscard]] bool IsOpen() const { return bOpen; }

    /** The chosen path, once, after the user confirms; empty while open, after cancel or taking */
    [[nodiscard]] TOptional<FString> TakeResult();

    /** Every chosen path, once, as TakeResult gives the first one */
    [[nodiscard]] TArray<FString> TakeResults();

    /** Why the dialog could not be shown, once */
    [[nodiscard]] TOptional<FString> TakeError();

private:
    /** Shows the dialog for files, for several with bMany */
    void ShowFiles(const class MWindow& Window, FStringView InFilterName, FStringView InFilterPattern,
        FStringView InDefaultLocation, bool bMany);

    /** Receives the outcome of the dialog. Can run on another thread */
    static void OnDialogClosed(void* UserData, const char* const* FileList, int Filter);

private: // Variables
    /** True while the dialog is on screen */
    TAtomic<bool> bOpen = false;

    /** Guards Results and Error, which the dialog can set from another thread */
    MMutex Mutex;

    /** The chosen paths, until they are taken */
    TArray<FString> Results;

    /** Why the dialog failed, until it is taken */
    TOptional<FString> Error;

    /** The filter name, kept alive while the dialog reads it */
    FString FilterName;

    /** The filter pattern, kept alive while the dialog reads it */
    FString FilterPattern;

    /** The filter itself, kept alive while the dialog reads it */
    TUniquePtr<struct SDL_DialogFileFilter> Filter;

    /** The start location, kept alive while the dialog reads it */
    FString DefaultLocation;
};
