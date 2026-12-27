#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"

#include "Core/FileSystem/Libraries/LFileErrorsLibrary.h"
#include "Core/FileSystem/Libraries/LFileStampsLibrary.h"
#include "Core/FileSystem/Libraries/LFolderListingLibrary.h"
#include "Core/FileSystem/Libraries/LStdPathConversionLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Types/FGuid.h"
#include "Core/Packing/Libraries/LPackedFilesLibrary.h"
#include "Core/Packing/Objects/MPackedFile.h"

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

/** The file at Path in a mounted packed file, or nothing; without one mounted this costs nothing */
static TOptional<LPackedFilesLibrary::FPlace> FindPacked(FStringView Path)
{
    return LPackedFilesLibrary::IsAnyMounted() ? LPackedFilesLibrary::Find(Path) : TOptional<LPackedFilesLibrary::FPlace>();
}

/** True when a mounted packed file has files in the folder Path */
static bool HasPackedFolder(FStringView Path)
{
    return LPackedFilesLibrary::IsAnyMounted() && LPackedFilesLibrary::HasFolder(Path);
}

/** Sorts Paths and leaves each once, whatever its capitals, as a packed file and the disk can both have it */
static void SortOnce(TArray<FString>& Paths)
{
    Paths.Sort();
    if (LPackedFilesLibrary::IsAnyMounted())
    {
        TSet<FString> Seen;
        Paths.RemoveAll([&Seen](const FString& Each)
        {
            const FString Lower = Each.ToLower();
            const bool bTwice = Seen.Contains(Lower);
            Seen.Add(Lower);
            return bTwice;
        });
    }
}

bool LFileSystemLibrary::Exists(FStringView Path)
{
    if (FindPacked(Path).IsSet() || HasPackedFolder(Path))
    {
        return true;
    }
    std::error_code Error;
    return std::filesystem::exists(LStdPathConversionLibrary::ToStdPath(Path), Error);
}

bool LFileSystemLibrary::IsFile(FStringView Path)
{
    if (FindPacked(Path).IsSet())
    {
        return true;
    }
    std::error_code Error;
    return std::filesystem::is_regular_file(LStdPathConversionLibrary::ToStdPath(Path), Error);
}

bool LFileSystemLibrary::IsDirectory(FStringView Path)
{
    if (HasPackedFolder(Path))
    {
        return true;
    }
    std::error_code Error;
    return std::filesystem::is_directory(LStdPathConversionLibrary::ToStdPath(Path), Error);
}

bool LFileSystemLibrary::IsDirectoryEmpty(FStringView Path)
{
    std::error_code Error;
    const std::filesystem::path StdPath = LStdPathConversionLibrary::ToStdPath(Path);
    if (!std::filesystem::exists(StdPath, Error))
    {
        return true;
    }
    return std::filesystem::is_directory(StdPath, Error) && std::filesystem::is_empty(StdPath, Error);
}

TResult<void> LFileSystemLibrary::CreateDirectories(FStringView Path)
{
    std::error_code Error;
    std::filesystem::create_directories(LStdPathConversionLibrary::ToStdPath(Path), Error);
    if (Error)
    {
        return MakeError("Cannot create the directory '{}': {}.", Path, LFileErrorsLibrary::GetReason(Error));
    }
    return {};
}

TResult<FString> LFileSystemLibrary::ReadTextFile(FStringView Path)
{
    const TResult<TArray<uint8>> Bytes = ReadBinaryFile(Path);
    ENGINE_RETURN_IF_ERROR(Bytes);
    return FString(FStringView(reinterpret_cast<const char*>(Bytes->GetData()), Bytes->Num()));
}

TArray<TResult<FString>> LFileSystemLibrary::ReadTextFiles(TArrayView<const FString> Paths, MJobSystem* Jobs)
{
    TArray<TResult<FString>> Texts;
    Texts.SetNum(Paths.Num(), FString());
    ForEachFile(Paths.Num(), Jobs, [Paths, &Texts](int32 Index)
    {
        Texts[Index] = ReadTextFile(Paths[Index]);
    });
    return Texts;
}

/** The part of Text before its first line that is Mark, or nothing when no line is */
static TOptional<FString> FindUntil(FStringView Text, FStringView Mark)
{
    for (int32 Start = 0; Start < Text.Len();)
    {
        const FStringView Rest = Text.RightChop(Start);
        const int32 End = Rest.Find("\n");
        const FStringView Line = End != IndexNone ? Rest.Left(End) : Rest;
        if (End != IndexNone && (Line.EndsWith("\r") ? Line.Left(Line.Len() - 1) : Line) == Mark)
        {
            return FString(Text.Left(Start));
        }
        Start += End != IndexNone ? End + 1 : Rest.Len();
    }
    return {};
}

TResult<FString> LFileSystemLibrary::ReadTextFileUntil(FStringView Path, FStringView Mark)
{
    if (const TOptional<LPackedFilesLibrary::FPlace> Packed = FindPacked(Path); Packed.IsSet())
    {
        // The mark is near the start, so the first block of a large file is enough
        const uint64 Size = Packed->Pack->GetEntries()[Packed->Entry].Size;
        for (const uint64 Most : {static_cast<uint64>(FPackBlock::MostBytes), Size})
        {
            const TResult<TArray<uint8>> Bytes = Packed->Pack->Read(Packed->Entry, Most);
            ENGINE_RETURN_IF_ERROR(Bytes);
            const FStringView Text = FStringView(reinterpret_cast<const char*>(Bytes->GetData()), Bytes->Num());
            if (TOptional<FString> Head = FindUntil(Text, Mark); Head.IsSet())
            {
                return MoveTemp(Head.GetValue());
            }
            if (Most >= Size)
            {
                return FString(Text);
            }
        }
    }
    std::ifstream File(LStdPathConversionLibrary::ToStdPath(Path), std::ios::binary);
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

TResult<TArray<uint8>> LFileSystemLibrary::ReadBinaryFile(FStringView Path)
{
    if (const TOptional<LPackedFilesLibrary::FPlace> Packed = FindPacked(Path); Packed.IsSet())
    {
        return Packed->Pack->Read(Packed->Entry);
    }
    std::ifstream File(LStdPathConversionLibrary::ToStdPath(Path), std::ios::binary | std::ios::ate);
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

TResult<void> LFileSystemLibrary::WriteTextFile(FStringView Path, FStringView Text)
{
    const std::filesystem::path Target = LStdPathConversionLibrary::ToStdPath(Path);
    if (Target.has_parent_path())
    {
        std::error_code Error;
        std::filesystem::create_directories(Target.parent_path(), Error);
        if (Error)
        {
            return MakeError("Cannot create the directory of '{}': {}.", Path, LFileErrorsLibrary::GetReason(Error));
        }
    }
    // Without the target's name, so that a path near the 260 characters of Windows still has room for it
    const std::filesystem::path Temporary = Target.parent_path() / LStdPathConversionLibrary::ToStdPath(FString::Format("{}.tmp", FGuid::NewGuid()));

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
        return MakeError("Cannot replace '{}': {}.", Path, LFileErrorsLibrary::GetReason(Error));
    }
    return {};
}

TResult<void> LFileSystemLibrary::AppendTextFile(FStringView Path, FStringView Text)
{
    std::ofstream File(LStdPathConversionLibrary::ToStdPath(Path), std::ios::binary | std::ios::app);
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

TResult<void> LFileSystemLibrary::WriteBinaryFile(FStringView Path, TArrayView<const uint8> Bytes)
{
    // The text writer writes its bytes as they are
    return WriteTextFile(Path, FStringView(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num()));
}

TResult<void> LFileSystemLibrary::CopyFile(FStringView Source, FStringView Destination)
{
    std::error_code Error;
    std::filesystem::copy_file(LStdPathConversionLibrary::ToStdPath(Source), LStdPathConversionLibrary::ToStdPath(Destination),
        std::filesystem::copy_options::overwrite_existing, Error);
    if (Error)
    {
        return MakeError("Cannot copy '{}' to '{}': {}.", Source, Destination, LFileErrorsLibrary::GetReason(Error));
    }
    return {};
}

TResult<void> LFileSystemLibrary::CopyDirectory(FStringView Source, FStringView Destination)
{
    if (Exists(Destination))
    {
        return MakeError("Cannot copy '{}' to '{}': it exists already.", Source, Destination);
    }
    ENGINE_RETURN_IF_ERROR(CreateDirectories(Destination));
    std::error_code Error;
    std::filesystem::copy(LStdPathConversionLibrary::ToStdPath(Source), LStdPathConversionLibrary::ToStdPath(Destination),
        std::filesystem::copy_options::recursive, Error);
    if (Error)
    {
        return MakeError("Cannot copy '{}' to '{}': {}.", Source, Destination, LFileErrorsLibrary::GetReason(Error));
    }
    return {};
}

TResult<void> LFileSystemLibrary::Move(FStringView Source, FStringView Destination)
{
    // A name that changes only its capitals finds itself on a disk that ignores them
    std::error_code Error;
    if (Exists(Destination) && !std::filesystem::equivalent(LStdPathConversionLibrary::ToStdPath(Source), LStdPathConversionLibrary::ToStdPath(Destination), Error))
    {
        return MakeError("Cannot move '{}' to '{}': it exists already.", Source, Destination);
    }
    std::filesystem::rename(LStdPathConversionLibrary::ToStdPath(Source), LStdPathConversionLibrary::ToStdPath(Destination), Error);
    if (Error)
    {
        return MakeError("Cannot move '{}' to '{}': {}.", Source, Destination, LFileErrorsLibrary::GetReason(Error));
    }
    return {};
}

TResult<void> LFileSystemLibrary::Replace(FStringView Source, FStringView Destination)
{
    std::error_code Error;
    std::filesystem::rename(LStdPathConversionLibrary::ToStdPath(Source), LStdPathConversionLibrary::ToStdPath(Destination), Error);
    if (Error)
    {
        return MakeError("Cannot move '{}' over '{}': {}.", Source, Destination, LFileErrorsLibrary::GetReason(Error));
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
    if (!Error || LFolderListingLibrary::IsLink(Path) || !std::filesystem::is_directory(Path, Unknown))
    {
        return Error;
    }
    TArray<FFolderItem> Items;
    Error = LFolderListingLibrary::List(Path, Items);
    for (int32 Index = 0; !Error && Index < Items.Num(); ++Index)
    {
        Error = DeleteAll(LStdPathConversionLibrary::ToStdPath(Items[Index].Path));
    }
    if (!Error)
    {
        std::filesystem::remove(Path, Error);
    }
    return Error;
}

TResult<void> LFileSystemLibrary::DeleteDirectoryRecursively(FStringView Path)
{
    if (const std::error_code Error = DeleteAll(LStdPathConversionLibrary::ToStdPath(Path)); Error)
    {
        return MakeError("Cannot delete '{}': {}.", Path, LFileErrorsLibrary::GetReason(Error));
    }
    return {};
}

TResult<void> LFileSystemLibrary::DeleteFile(FStringView Path)
{
    std::error_code Error;
    std::filesystem::remove(LStdPathConversionLibrary::ToStdPath(Path), Error);
    if (Error)
    {
        return MakeError("Cannot delete '{}': {}.", Path, LFileErrorsLibrary::GetReason(Error));
    }
    return {};
}

TOptional<uint64> LFileSystemLibrary::GetChangeStamp(FStringView Path)
{
    if (const TOptional<LPackedFilesLibrary::FPlace> Packed = FindPacked(Path); Packed.IsSet())
    {
        return Packed->Pack->GetStamp(Packed->Entry);
    }
    return LFileStampsLibrary::FindStamp(LStdPathConversionLibrary::ToStdPath(Path));
}

TArray<TOptional<uint64>> LFileSystemLibrary::GetChangeStamps(TArrayView<const FString> Paths, MJobSystem* Jobs)
{
    TArray<TOptional<uint64>> Stamps;
    Stamps.SetNum(Paths.Num());
    ForEachFile(Paths.Num(), Jobs, [Paths, &Stamps](int32 Index)
    {
        Stamps[Index] = GetChangeStamp(Paths[Index]);
    });
    return Stamps;
}

TOptional<uint64> LFileSystemLibrary::GetFileSize(FStringView Path)
{
    if (const TOptional<LPackedFilesLibrary::FPlace> Packed = FindPacked(Path); Packed.IsSet())
    {
        return Packed->Pack->GetEntries()[Packed->Entry].Size;
    }
    std::error_code Error;
    const uintmax_t Size = std::filesystem::file_size(LStdPathConversionLibrary::ToStdPath(Path), Error);
    if (Error)
    {
        return {};
    }
    return static_cast<uint64>(Size);
}

TOptional<double> LFileSystemLibrary::GetSecondsSinceChange(FStringView Path)
{
    const TOptional<std::chrono::system_clock::time_point> Time = LFileStampsLibrary::FindTime(LStdPathConversionLibrary::ToStdPath(Path));
    if (!Time.IsSet())
    {
        return {};
    }
    return std::chrono::duration<double>(std::chrono::system_clock::now() - *Time).count();
}

TResult<TArray<FString>> LFileSystemLibrary::ListFiles(FStringView Directory, bool bRecursive)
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
    const bool bPacked = LPackedFilesLibrary::IsAnyMounted() && LPackedFilesLibrary::AddFiles(Directory, bRecursive, Files);
    for (int32 Index = 0; Index < Folders.Num(); ++Index)
    {
        TArray<FFolderItem> Items;
        if (const std::error_code Error = LFolderListingLibrary::List(LStdPathConversionLibrary::ToStdPath(Folders[Index]), Items); Error)
        {
            // A link to nothing, a path too long to open, or a folder that was just deleted has no files
            if ((Index > 0 || bPacked) && Error == std::errc::no_such_file_or_directory)
            {
                continue;
            }
            return MakeError("Cannot list the files in '{}': {}.", Directory, LFileErrorsLibrary::GetReason(Error.default_error_condition()));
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
    SortOnce(Files);
    return Files;
}

TResult<TArray<FString>> LFileSystemLibrary::ListDirectories(FStringView Directory)
{
    TArray<FString> Directories;
    const bool bPacked = LPackedFilesLibrary::IsAnyMounted() && LPackedFilesLibrary::AddFolders(Directory, Directories);
    TArray<FFolderItem> Items;
    if (const std::error_code Error = LFolderListingLibrary::List(LStdPathConversionLibrary::ToStdPath(Directory), Items);
        Error && (!bPacked || Error != std::errc::no_such_file_or_directory))
    {
        return MakeError("Cannot list the directories in '{}': {}.", Directory, LFileErrorsLibrary::GetReason(Error.default_error_condition()));
    }
    for (FFolderItem& Item : Items)
    {
        if (Item.bFolder)
        {
            Directories.Add(MoveTemp(Item.Path));
        }
    }
    SortOnce(Directories);
    return Directories;
}

FString LFileSystemLibrary::GetCurrentDirectory()
{
    std::error_code Error;
    return LStdPathConversionLibrary::FromStdPath(std::filesystem::current_path(Error));
}

FString LFileSystemLibrary::GetTempDirectory()
{
    std::error_code Error;
    return LStdPathConversionLibrary::FromStdPath(std::filesystem::temp_directory_path(Error));
}
