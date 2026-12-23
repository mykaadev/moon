#include "FileSystem/Library/FFileSystem.h"

#include "FileSystem/Library/FFileErrors.h"
#include "FileSystem/Library/FFileStamps.h"
#include "FileSystem/Library/FFolderListing.h"
#include "FileSystem/Library/FStdPathConversion.h"
#include "Jobs/MJobSystem.h"
#include "Misc/FGuid.h"

#include <chrono>
#include <fstream>
#include <string>
#include <system_error>

/** Asks the disk about Count files, on the worker threads of Jobs when it is given */
static void ForEachFile(int32 Count, MJobSystem* Jobs, const TFunction<void(int32)>& Ask)
{
    const auto AskBatch = [&Ask](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            Ask(Index);
        }
    };

    // The disk takes far longer than handing a file to a thread
    static constexpr int32 MinBatch = 8;
    if (Jobs != nullptr)
    {
        // Only these files, as another system's long job would hold up the caller
        Jobs->WaitOwn(Jobs->Start(Count, MinBatch, AskBatch));
    }
    else
    {
        AskBatch(0, Count, 0);
    }
}

bool FFileSystem::Exists(FStringView Path)
{
    std::error_code Error;
    return std::filesystem::exists(FStdPathConversion::ToStdPath(Path), Error);
}

bool FFileSystem::IsFile(FStringView Path)
{
    std::error_code Error;
    return std::filesystem::is_regular_file(FStdPathConversion::ToStdPath(Path), Error);
}

bool FFileSystem::IsDirectory(FStringView Path)
{
    std::error_code Error;
    return std::filesystem::is_directory(FStdPathConversion::ToStdPath(Path), Error);
}

bool FFileSystem::IsDirectoryEmpty(FStringView Path)
{
    std::error_code Error;
    const std::filesystem::path StdPath = FStdPathConversion::ToStdPath(Path);
    if (!std::filesystem::exists(StdPath, Error))
    {
        return true;
    }
    return std::filesystem::is_directory(StdPath, Error) && std::filesystem::is_empty(StdPath, Error);
}

TResult<void> FFileSystem::CreateDirectories(FStringView Path)
{
    std::error_code Error;
    std::filesystem::create_directories(FStdPathConversion::ToStdPath(Path), Error);
    if (Error)
    {
        return MakeError("Cannot create the directory '{}': {}.", Path, FFileErrors::GetReason(Error));
    }
    return {};
}

TResult<FString> FFileSystem::ReadTextFile(FStringView Path)
{
    const TResult<TArray<uint8>> Bytes = ReadBinaryFile(Path);
    ENGINE_RETURN_IF_ERROR(Bytes);
    return FString(FStringView(reinterpret_cast<const char*>(Bytes->GetData()), Bytes->Num()));
}

TArray<TResult<FString>> FFileSystem::ReadTextFiles(TArrayView<const FString> Paths, MJobSystem* Jobs)
{
    TArray<TResult<FString>> Texts;
    Texts.SetNum(Paths.Num(), FString());
    ForEachFile(Paths.Num(), Jobs, [Paths, &Texts](int32 Index)
    {
        Texts[Index] = ReadTextFile(Paths[Index]);
    });
    return Texts;
}

TResult<FString> FFileSystem::ReadTextFileUntil(FStringView Path, FStringView Mark)
{
    std::ifstream File(FStdPathConversion::ToStdPath(Path), std::ios::binary);
    if (!File)
    {
        return MakeError("Cannot open '{}' for reading. Make sure that the file exists.", Path);
    }

    // Line by line, so a large file is read only up to its mark
    const std::string_view Wanted(Mark.GetData(), static_cast<size_t>(Mark.Len()));
    std::string Contents;
    std::string Line;
    while (std::getline(File, Line))
    {
        const std::string_view Trimmed = !Line.empty() && Line.back() == '\r' ? std::string_view(Line).substr(0, Line.size() - 1) : std::string_view(Line);
        if (Trimmed == Wanted)
        {
            break;
        }
        Contents += Line;
        Contents += '\n';
    }
    if (File.bad())
    {
        return MakeError("Cannot read '{}'.", Path);
    }
    return FString(MoveTemp(Contents));
}

TResult<TArray<uint8>> FFileSystem::ReadBinaryFile(FStringView Path)
{
    std::ifstream File(FStdPathConversion::ToStdPath(Path), std::ios::binary | std::ios::ate);
    if (!File)
    {
        return MakeError("Cannot open '{}' for reading. Make sure that the file exists.", Path);
    }

    const std::streamsize Size = File.tellg();
    if (Size < 0 || Size > INT32_MAX)
    {
        return MakeError("Cannot read '{}': the file is too large.", Path);
    }

    TArray<uint8> Bytes;
    Bytes.SetNum(static_cast<int32>(Size));
    File.seekg(0);
    if (!File.read(reinterpret_cast<char*>(Bytes.GetData()), Size))
    {
        return MakeError("Cannot read '{}'.", Path);
    }
    return Bytes;
}

TResult<void> FFileSystem::WriteTextFile(FStringView Path, FStringView Text)
{
    const std::filesystem::path Target = FStdPathConversion::ToStdPath(Path);
    if (Target.has_parent_path())
    {
        std::error_code Error;
        std::filesystem::create_directories(Target.parent_path(), Error);
        if (Error)
        {
            return MakeError("Cannot create the directory of '{}': {}.", Path, FFileErrors::GetReason(Error));
        }
    }
    // Without the target's name, so that a path near the 260 characters of Windows still has room for it
    const std::filesystem::path Temporary = Target.parent_path() / FStdPathConversion::ToStdPath(FString::Format("{}.tmp", FGuid::NewGuid()));

    {
        std::ofstream File(Temporary, std::ios::binary | std::ios::trunc);
        if (!File)
        {
            return MakeError("Cannot open '{}' for writing. Make sure that its directory exists and is writable.", Path);
        }
        File.write(Text.GetData(), Text.Len());
        File.flush();
        if (!File)
        {
            std::error_code Ignored;
            std::filesystem::remove(Temporary, Ignored);
            return MakeError("Cannot write '{}'.", Path);
        }
    }

    std::error_code Error;
    std::filesystem::rename(Temporary, Target, Error);
    if (Error)
    {
        std::error_code Ignored;
        std::filesystem::remove(Temporary, Ignored);
        return MakeError("Cannot replace '{}': {}.", Path, FFileErrors::GetReason(Error));
    }
    return {};
}

TResult<void> FFileSystem::AppendTextFile(FStringView Path, FStringView Text)
{
    std::ofstream File(FStdPathConversion::ToStdPath(Path), std::ios::binary | std::ios::app);
    if (!File)
    {
        return MakeError("Cannot open '{}' for writing. Make sure that its directory exists and is writable.", Path);
    }
    File.write(Text.GetData(), Text.Len());
    File.flush();
    if (!File)
    {
        return MakeError("Cannot write '{}'.", Path);
    }
    return {};
}

TResult<void> FFileSystem::WriteBinaryFile(FStringView Path, TArrayView<const uint8> Bytes)
{
    // The text writer writes its bytes as they are
    return WriteTextFile(Path, FStringView(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num()));
}

TResult<void> FFileSystem::CopyFile(FStringView Source, FStringView Destination)
{
    std::error_code Error;
    std::filesystem::copy_file(FStdPathConversion::ToStdPath(Source), FStdPathConversion::ToStdPath(Destination),
        std::filesystem::copy_options::overwrite_existing, Error);
    if (Error)
    {
        return MakeError("Cannot copy '{}' to '{}': {}.", Source, Destination, FFileErrors::GetReason(Error));
    }
    return {};
}

TResult<void> FFileSystem::CopyDirectory(FStringView Source, FStringView Destination)
{
    if (Exists(Destination))
    {
        return MakeError("Cannot copy '{}' to '{}': it exists already.", Source, Destination);
    }
    ENGINE_RETURN_IF_ERROR(CreateDirectories(Destination));
    std::error_code Error;
    std::filesystem::copy(FStdPathConversion::ToStdPath(Source), FStdPathConversion::ToStdPath(Destination),
        std::filesystem::copy_options::recursive, Error);
    if (Error)
    {
        return MakeError("Cannot copy '{}' to '{}': {}.", Source, Destination, FFileErrors::GetReason(Error));
    }
    return {};
}

TResult<void> FFileSystem::Move(FStringView Source, FStringView Destination)
{
    // A name that changes only its capitals finds itself on a disk that ignores them
    std::error_code Error;
    if (Exists(Destination) && !std::filesystem::equivalent(FStdPathConversion::ToStdPath(Source), FStdPathConversion::ToStdPath(Destination), Error))
    {
        return MakeError("Cannot move '{}' to '{}': it exists already.", Source, Destination);
    }
    std::filesystem::rename(FStdPathConversion::ToStdPath(Source), FStdPathConversion::ToStdPath(Destination), Error);
    if (Error)
    {
        return MakeError("Cannot move '{}' to '{}': {}.", Source, Destination, FFileErrors::GetReason(Error));
    }
    return {};
}

TResult<void> FFileSystem::Replace(FStringView Source, FStringView Destination)
{
    std::error_code Error;
    std::filesystem::rename(FStdPathConversion::ToStdPath(Source), FStdPathConversion::ToStdPath(Destination), Error);
    if (Error)
    {
        return MakeError("Cannot move '{}' over '{}': {}.", Source, Destination, FFileErrors::GetReason(Error));
    }
    return {};
}

/** Deletes a file, a link without what it leads to, or a folder with what is in it */
static std::error_code DeleteAll(const std::filesystem::path& Path)
{
    // On Windows, std::filesystem::remove_all also empties the folders that links lead to
    std::error_code Error;
    std::filesystem::remove(Path, Error);
    std::error_code Unknown;
    if (!Error || FFolderListing::IsLink(Path) || !std::filesystem::is_directory(Path, Unknown))
    {
        return Error;
    }
    TArray<FFolderItem> Items;
    Error = FFolderListing::List(Path, Items);
    for (int32 Index = 0; !Error && Index < Items.Num(); ++Index)
    {
        Error = DeleteAll(FStdPathConversion::ToStdPath(Items[Index].Path));
    }
    if (!Error)
    {
        std::filesystem::remove(Path, Error);
    }
    return Error;
}

TResult<void> FFileSystem::DeleteDirectoryRecursively(FStringView Path)
{
    if (const std::error_code Error = DeleteAll(FStdPathConversion::ToStdPath(Path)); Error)
    {
        return MakeError("Cannot delete '{}': {}.", Path, FFileErrors::GetReason(Error));
    }
    return {};
}

TResult<void> FFileSystem::DeleteFile(FStringView Path)
{
    std::error_code Error;
    std::filesystem::remove(FStdPathConversion::ToStdPath(Path), Error);
    if (Error)
    {
        return MakeError("Cannot delete '{}': {}.", Path, FFileErrors::GetReason(Error));
    }
    return {};
}

TOptional<uint64> FFileSystem::GetChangeStamp(FStringView Path)
{
    return FFileStamps::FindStamp(FStdPathConversion::ToStdPath(Path));
}

TArray<TOptional<uint64>> FFileSystem::GetChangeStamps(TArrayView<const FString> Paths, MJobSystem* Jobs)
{
    TArray<TOptional<uint64>> Stamps;
    Stamps.SetNum(Paths.Num());
    ForEachFile(Paths.Num(), Jobs, [Paths, &Stamps](int32 Index)
    {
        Stamps[Index] = GetChangeStamp(Paths[Index]);
    });
    return Stamps;
}

TOptional<uint64> FFileSystem::GetFileSize(FStringView Path)
{
    std::error_code Error;
    const uintmax_t Size = std::filesystem::file_size(FStdPathConversion::ToStdPath(Path), Error);
    if (Error)
    {
        return {};
    }
    return static_cast<uint64>(Size);
}

TOptional<double> FFileSystem::GetSecondsSinceChange(FStringView Path)
{
    const TOptional<std::chrono::system_clock::time_point> Time = FFileStamps::FindTime(FStdPathConversion::ToStdPath(Path));
    if (!Time.IsSet())
    {
        return {};
    }
    return std::chrono::duration<double>(std::chrono::system_clock::now() - *Time).count();
}

TResult<TArray<FString>> FFileSystem::ListFiles(FStringView Directory, bool bRecursive)
{
#if defined(_WIN32)
    // Projects share folders through links here
    static constexpr bool bFollowLinks = true;
#else
    static constexpr bool bFollowLinks = false;
#endif
    TArray<FString> Files;
    TArray<FString> Folders;
    Folders.Emplace(Directory);
    for (int32 Index = 0; Index < Folders.Num(); ++Index)
    {
        TArray<FFolderItem> Items;
        if (const std::error_code Error = FFolderListing::List(FStdPathConversion::ToStdPath(Folders[Index]), Items); Error)
        {
            // A link to nothing, a path too long to open, or a folder that was just deleted has no files
            if (Index > 0 && Error == std::errc::no_such_file_or_directory)
            {
                continue;
            }
            return MakeError("Cannot list the files in '{}': {}.", Directory, FFileErrors::GetReason(Error.default_error_condition()));
        }
        for (FFolderItem& Item : Items)
        {
            if (!Item.bFolder)
            {
                // A long path may be one that Windows cannot open
                static constexpr int32 LongPath = 260;
                if (Item.Path.Len() < LongPath || Exists(Item.Path))
                {
                    Files.Add(MoveTemp(Item.Path));
                }
            }
            else if (bRecursive && (bFollowLinks || !Item.bLink))
            {
                Folders.Add(MoveTemp(Item.Path));
            }
        }
    }
    Files.Sort();
    return Files;
}

TResult<TArray<FString>> FFileSystem::ListDirectories(FStringView Directory)
{
    TArray<FFolderItem> Items;
    if (const std::error_code Error = FFolderListing::List(FStdPathConversion::ToStdPath(Directory), Items); Error)
    {
        return MakeError("Cannot list the directories in '{}': {}.", Directory, FFileErrors::GetReason(Error.default_error_condition()));
    }
    TArray<FString> Directories;
    for (FFolderItem& Item : Items)
    {
        if (Item.bFolder)
        {
            Directories.Add(MoveTemp(Item.Path));
        }
    }
    Directories.Sort();
    return Directories;
}

FString FFileSystem::GetCurrentDirectory()
{
    std::error_code Error;
    return FStdPathConversion::FromStdPath(std::filesystem::current_path(Error));
}

FString FFileSystem::GetTempDirectory()
{
    std::error_code Error;
    return FStdPathConversion::FromStdPath(std::filesystem::temp_directory_path(Error));
}
