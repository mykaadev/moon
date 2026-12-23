#include "FileSystem/Library/FFileStamps.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "FileSystem/Library/FStdPathConversion.h"

#if defined(_WIN32)
    #include <windows.h>

/** The ticks of a time as Windows gives it, tenths of microseconds since the year 1601 */
static uint64 GetTicks(const FILETIME& Time)
{
    return (static_cast<uint64>(Time.dwHighDateTime) << 32) | Time.dwLowDateTime;
}

/** The stamp of a file with a time and a size, as Windows gives them */
static uint64 MakeStamp(const FILETIME& Time, DWORD SizeHigh, DWORD SizeLow)
{
    return HashCombine(GetTicks(Time), (static_cast<uint64>(SizeHigh) << 32) | SizeLow);
}
#endif

void FFileStamps::List(FStringView Folder, TMap<FString, uint64>& OutStamps)
{
#if defined(_WIN32)
    // One listing has the times and sizes of a whole folder, where asking for each file opens it
    WIN32_FIND_DATAW Found;
    const std::filesystem::path Pattern = FStdPathConversion::ToStdPath(FPath::Combine(Folder, "*"));
    const HANDLE Search = FindFirstFileExW(Pattern.c_str(), FindExInfoBasic, &Found, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (Search == INVALID_HANDLE_VALUE)
    {
        return;
    }
    do
    {
        const std::wstring_view Name = Found.cFileName;
        if (Name == L"." || Name == L"..")
        {
            continue;
        }
        const FString Path = FPath::Combine(Folder, FStdPathConversion::FromStdPath(std::filesystem::path(Name)));
        if ((Found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
        {
            OutStamps.Add(Path, MakeStamp(Found.ftLastWriteTime, Found.nFileSizeHigh, Found.nFileSizeLow));
            continue;
        }

        // A link to a folder can lead back up, so it is not followed
        const bool bLink = (Found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0
            && (Found.dwReserved0 == IO_REPARSE_TAG_SYMLINK || Found.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT);
        if (!bLink)
        {
            List(Path, OutStamps);
        }
    } while (FindNextFileW(Search, &Found) != 0);
    FindClose(Search);
#else
    if (const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Folder, true); Files.IsOk())
    {
        for (const FString& File : Files.GetValue())
        {
            const FString Path = FPath::Normalize(File);
            OutStamps.Add(Path, FFileSystem::GetChangeStamp(Path).Get(0));
        }
    }
#endif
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
    State.Stamp = State.bFolder ? 0 : MakeStamp(Data.ftLastWriteTime, Data.nFileSizeHigh, Data.nFileSizeLow);
#else
    State.bFolder = FFileSystem::IsDirectory(Path);
    State.bExists = State.bFolder || FFileSystem::IsFile(Path);
    State.Stamp = State.bExists && !State.bFolder ? FFileSystem::GetChangeStamp(Path).Get(0) : 0;
#endif
    return State;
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
