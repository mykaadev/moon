#pragma once

#include "Core/CoreMinimal.h"

// A path under a watched folder where something happened
struct FFolderEvent final
{
    /** The path */
    FString Path;

    /** True when a file or folder appeared there, or when everything under the folder may have changed */
    bool bAppeared = false;
};

// The change events of Windows for a folder and all under it; other systems have none here
class MFolderEvents final
{
public: // Functions
    /** The events of Directory from now on, or null when the system has none for it */
    [[nodiscard]] static TUniquePtr<MFolderEvents> Create(FStringView Directory);

    /** Stops the events */
    ~MFolderEvents();

    MFolderEvents(const MFolderEvents&) = delete;
    MFolderEvents& operator=(const MFolderEvents&) = delete;

    /** Adds what happened since the last call to OutEvents, without waiting; false when no more events will come */
    [[nodiscard]] bool Read(TArray<FFolderEvent>& OutEvents);

private:
    // The system's side of the events, which stays at one address
    struct FState;

    /** Constructor */
    explicit MFolderEvents(FStringView InDirectory);

    /** Asks the system for the next events */
    [[nodiscard]] bool Start();

private: // Variables
    /** The watched folder */
    FString Directory;

    /** The system's side */
    TUniquePtr<FState> State;
};
