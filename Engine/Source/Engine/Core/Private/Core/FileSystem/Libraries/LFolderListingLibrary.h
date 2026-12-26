#pragma once

#include "Core/CoreMinimal.h"

#include <filesystem>
#include <system_error>

// One file or folder in a folder
struct FFolderItem final
{
    /** The full path */
    FString Path;

    /** True for a folder, also when it is a link to one */
    bool bFolder = false;

    /** True for a link to a file or folder, which can be gone or lead back up */
    bool bLink = false;

    /** Changes when the file changes; 0 for a folder, and where the system does not tell it with the list */
    uint64 Stamp = 0;
};

// Asks the system once for all that a folder holds, where it can, as a question for each file opens it
class LFolderListingLibrary final
{
public: // Functions
    LFolderListingLibrary() = delete;

    /** Adds what is directly in Folder to OutItems, in any order, until an error */
    static std::error_code List(const std::filesystem::path& Folder, TArray<FFolderItem>& OutItems);

    /** True when Path is a link to a file or folder */
    [[nodiscard]] static bool IsLink(const std::filesystem::path& Path);

    /** The stamp of a file with a time and a size */
    [[nodiscard]] static uint64 MakeStamp(uint64 Ticks, uint64 Size) { return HashCombine(Ticks, Size); }
};
