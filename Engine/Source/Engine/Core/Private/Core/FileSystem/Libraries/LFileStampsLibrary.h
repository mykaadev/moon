#pragma once

#include "Core/CoreMinimal.h"

#include <chrono>
#include <filesystem>

// What the disk has at a path
struct FFileState final
{
    /** True when something is there, named with exactly the path's letters */
    bool bExists = false;

    /** True when it is a folder */
    bool bFolder = false;

    /** Changes when the file changes; 0 for a folder */
    uint64 Stamp = 0;
};

// Finds which files changed by their times and sizes, without opening them where the system can
class LFileStampsLibrary final
{
public: // Functions
    LFileStampsLibrary() = delete;

    /** Adds the stamp of every file under Folder to OutStamps, by path */
    static void List(FStringView Folder, TMap<FString, uint64>& OutStamps);

    /** What is at Path now */
    [[nodiscard]] static FFileState Find(FStringView Path);

    /** The stamp of the file at Path; nothing when it is not there */
    [[nodiscard]] static TOptional<uint64> FindStamp(const std::filesystem::path& Path);

    /** When what is at Path last changed, as exact as the system knows it; nothing when nothing is there */
    [[nodiscard]] static TOptional<std::chrono::system_clock::time_point> FindTime(const std::filesystem::path& Path);
};
