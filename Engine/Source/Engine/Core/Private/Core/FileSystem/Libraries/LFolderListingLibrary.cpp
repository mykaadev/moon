#include "Core/FileSystem/Libraries/LFolderListingLibrary.h"

#include "Core/FileSystem/Libraries/LStdPathConversionLibrary.h"

#if defined(_WIN32)
    #include <windows.h>

/** True when Found is a link, and not another special file such as one that is only in the cloud */
static bool IsLinkEntry(const WIN32_FIND_DATAW& Found)
{
    return (Found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0
        && (Found.dwReserved0 == IO_REPARSE_TAG_SYMLINK || Found.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT);
}
#endif

bool LFolderListingLibrary::IsLink(const std::filesystem::path& Path)
{
#if defined(_WIN32)
    WIN32_FIND_DATAW Found;
    const HANDLE Search = FindFirstFileW(Path.c_str(), &Found);
    if (Search == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    FindClose(Search);
    return IsLinkEntry(Found);
#else
    std::error_code Unknown;
    return std::filesystem::is_symlink(Path, Unknown);
#endif
}

std::error_code LFolderListingLibrary::List(const std::filesystem::path& Folder, TArray<FFolderItem>& OutItems)
{
#if defined(_WIN32)
    if (Folder.empty())
    {
        return std::make_error_code(std::errc::no_such_file_or_directory);
    }
    WIN32_FIND_DATAW Found;
    const std::filesystem::path Pattern = Folder / L"*";
    const HANDLE Search = FindFirstFileExW(Pattern.c_str(), FindExInfoBasic, &Found, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (Search == INVALID_HANDLE_VALUE)
    {
        // Only the root of an empty drive has nothing at all to find
        const DWORD Problem = GetLastError();
        return Problem == ERROR_FILE_NOT_FOUND ? std::error_code() : std::error_code(static_cast<int>(Problem), std::system_category());
    }
    do
    {
        const std::wstring_view Name = Found.cFileName;
        if (Name == L"." || Name == L"..")
        {
            continue;
        }
        FFolderItem Item;
        Item.Path = LStdPathConversionLibrary::FromStdPath(Folder / Name);
        Item.bFolder = (Found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        Item.bLink = IsLinkEntry(Found);
        if (!Item.bFolder)
        {
            const uint64 Ticks = (static_cast<uint64>(Found.ftLastWriteTime.dwHighDateTime) << 32) | Found.ftLastWriteTime.dwLowDateTime;
            Item.Stamp = MakeStamp(Ticks, (static_cast<uint64>(Found.nFileSizeHigh) << 32) | Found.nFileSizeLow);
        }
        OutItems.Add(MoveTemp(Item));
    } while (FindNextFileW(Search, &Found) != 0);
    const DWORD Problem = GetLastError();
    FindClose(Search);
    return Problem == ERROR_NO_MORE_FILES ? std::error_code() : std::error_code(static_cast<int>(Problem), std::system_category());
#else
    std::error_code Error;
    for (std::filesystem::directory_iterator It(Folder, Error), End; !Error && It != End; It.increment(Error))
    {
        std::error_code Unknown;
        FFolderItem Item;
        Item.bFolder = It->is_directory(Unknown);
        Item.bLink = It->is_symlink(Unknown);
        if (Item.bFolder || Item.bLink || It->is_regular_file(Unknown))
        {
            Item.Path = LStdPathConversionLibrary::FromStdPath(It->path());
            OutItems.Add(MoveTemp(Item));
        }
    }
    return Error;
#endif
}
