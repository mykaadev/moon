#include "FileSystem/Library/FFileStamps.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FFolderListing.h"
#include "FileSystem/Library/FPath.h"
#include "FileSystem/Library/FStdPathConversion.h"

#if defined(_WIN32)
    #include <windows.h>

/** The ticks of a time as Windows gives it, tenths of microseconds since the year 1601 */
static uint64 GetTicks(const FILETIME& Time)
{
    return (static_cast<uint64>(Time.dwHighDateTime) << 32) | Time.dwLowDateTime;
}

/** The stamp of a file that Windows told all about in one question */
static uint64 MakeStamp(const WIN32_FILE_ATTRIBUTE_DATA& Data)
{
    return FFolderListing::MakeStamp(GetTicks(Data.ftLastWriteTime), (static_cast<uint64>(Data.nFileSizeHigh) << 32) | Data.nFileSizeLow);
}
#endif

void FFileStamps::List(FStringView Folder, TMap<FString, uint64>& OutStamps)
{
    // A folder that cannot be listed has nothing to compare
    TArray<FFolderItem> Items;
    (void)FFolderListing::List(FStdPathConversion::ToStdPath(Folder), Items);
    for (const FFolderItem& Item : Items)
    {
        if (!Item.bFolder)
        {
            OutStamps.Add(Item.Path, Item.Stamp != 0 ? Item.Stamp : FFileSystem::GetChangeStamp(Item.Path).Get(0));
        }
        else if (!Item.bLink)
        {
            // A link to a folder can lead back up, so it is not followed
            List(Item.Path, OutStamps);
        }
    }
}

FFileState FFileStamps::Find(FStringView Path)
{
    FFileState State;
#if defined(_WIN32)
    // The name as it is on the disk, as a new spelling of a name is another file to who looks it up
    const std::filesystem::path Wide = FStdPathConversion::ToStdPath(Path);
    WIN32_FIND_DATAW Found;
    const HANDLE Search = FindFirstFileW(Wide.c_str(), &Found);
    if (Search == INVALID_HANDLE_VALUE)
    {
        return State;
    }
    FindClose(Search);

    // The file itself knows its time before its folder does
    WIN32_FILE_ATTRIBUTE_DATA Data;
    if (Wide.filename() != Found.cFileName || GetFileAttributesExW(Wide.c_str(), GetFileExInfoStandard, &Data) == 0)
    {
        return State;
    }
    State.bExists = true;
    State.bFolder = (Data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    State.Stamp = State.bFolder ? 0 : MakeStamp(Data);
#else
    State.bFolder = FFileSystem::IsDirectory(Path);
    State.bExists = State.bFolder || FFileSystem::IsFile(Path);
    State.Stamp = State.bExists && !State.bFolder ? FFileSystem::GetChangeStamp(Path).Get(0) : 0;
#endif
    return State;
}

TOptional<uint64> FFileStamps::FindStamp(const std::filesystem::path& Path)
{
#if defined(_WIN32)
    WIN32_FILE_ATTRIBUTE_DATA Data;
    if (GetFileAttributesExW(Path.c_str(), GetFileExInfoStandard, &Data) == 0)
    {
        return {};
    }
    return MakeStamp(Data);
#else
    const TOptional<std::chrono::system_clock::time_point> Time = FindTime(Path);
    if (!Time.IsSet())
    {
        return {};
    }
    std::error_code Error;
    const uintmax_t Size = std::filesystem::file_size(Path, Error);
    return FFolderListing::MakeStamp(static_cast<uint64>(Time->time_since_epoch().count()), Error ? 0ull : static_cast<uint64>(Size));
#endif
}

TOptional<std::chrono::system_clock::time_point> FFileStamps::FindTime(const std::filesystem::path& Path)
{
#if defined(_WIN32)
    // std::filesystem knows only the whole second here, and two files or two changes often share one
    WIN32_FILE_ATTRIBUTE_DATA Data;
    if (GetFileAttributesExW(Path.c_str(), GetFileExInfoStandard, &Data) == 0)
    {
        return {};
    }
    using FTicks = std::chrono::duration<int64, std::ratio<1, 10'000'000>>;
    static constexpr int64 TicksTo1970 = 116'444'736'000'000'000;
    const FTicks Since1970 = FTicks(static_cast<int64>(GetTicks(Data.ftLastWriteTime)) - TicksTo1970);
    return std::chrono::system_clock::time_point(std::chrono::duration_cast<std::chrono::system_clock::duration>(Since1970));
#else
    std::error_code Error;
    const std::filesystem::file_time_type Time = std::filesystem::last_write_time(Path, Error);
    if (Error)
    {
        return {};
    }
    return std::chrono::time_point_cast<std::chrono::system_clock::duration>(std::chrono::file_clock::to_sys(Time));
#endif
}
