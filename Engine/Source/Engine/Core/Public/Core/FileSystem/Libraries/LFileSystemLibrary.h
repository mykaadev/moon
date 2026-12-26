#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Containers/Types/TArrayView.h"
#include "Core/Misc/Types/TResult.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FStringView.h"

// Reads, writes and inspects files and directories
class LFileSystemLibrary final
{
public: // Functions
    LFileSystemLibrary() = delete;

    /** True when a file or directory exists at Path */
    [[nodiscard]] static bool Exists(FStringView Path);

    /** True when Path is a regular file */
    [[nodiscard]] static bool IsFile(FStringView Path);

    /** True when Path is a directory */
    [[nodiscard]] static bool IsDirectory(FStringView Path);

    /** True for a directory with nothing in it, and for a path that does not exist */
    [[nodiscard]] static bool IsDirectoryEmpty(FStringView Path);

    /** Creates the directory and any missing parents. Succeeds when it already exists */
    static TResult<void> CreateDirectories(FStringView Path);

    /** The whole file as text */
    [[nodiscard]] static TResult<FString> ReadTextFile(FStringView Path);

    /** The text or the error of each of Paths, read on the worker threads of Jobs when it is given */
    [[nodiscard]] static TArray<TResult<FString>> ReadTextFiles(TArrayView<const FString> Paths, class MJobSystem* Jobs);

    /** The text of Path before its first line that is Mark, or all of it when none is */
    [[nodiscard]] static TResult<FString> ReadTextFileUntil(FStringView Path, FStringView Mark);

    /** Replaces the file's contents with Text via a temporary file */
    static TResult<void> WriteTextFile(FStringView Path, FStringView Text);

    /** Adds Text at the end of the file, and makes the file when it does not exist; a crash can leave a part of Text */
    static TResult<void> AppendTextFile(FStringView Path, FStringView Text);

    /** Replaces the contents of the file with Bytes, through a temporary file as WriteTextFile does */
    static TResult<void> WriteBinaryFile(FStringView Path, TArrayView<const uint8> Bytes);

    /** Reads a whole file as bytes, such as an image or a font */
    [[nodiscard]] static TResult<TArray<uint8>> ReadBinaryFile(FStringView Path);

    /** Copies a file, and replaces Destination when it exists */
    static TResult<void> CopyFile(FStringView Source, FStringView Destination);

    /** Copies the directory Source and its contents to Destination; fails when Destination exists */
    static TResult<void> CopyDirectory(FStringView Source, FStringView Destination);

    /** Moves or renames Source to Destination, whose directory must exist */
    static TResult<void> Move(FStringView Source, FStringView Destination);

    /** Moves the file Source over Destination in one step, replacing it when it exists */
    static TResult<void> Replace(FStringView Source, FStringView Destination);

    /** Deletes a directory and everything in it, but not what its links lead to. Succeeds when it does not exist */
    static TResult<void> DeleteDirectoryRecursively(FStringView Path);

    /** Deletes a file. Succeeds when it does not exist */
    static TResult<void> DeleteFile(FStringView Path);

    /** Full paths of the files in Directory, sorted */
    [[nodiscard]] static TResult<TArray<FString>> ListFiles(FStringView Directory, bool bRecursive = false);

    /** Full paths of the directories directly in Directory, sorted */
    [[nodiscard]] static TResult<TArray<FString>> ListDirectories(FStringView Directory);

    /** A stamp of the file's modification time and size */
    [[nodiscard]] static TOptional<uint64> GetChangeStamp(FStringView Path);

    /** GetChangeStamp of each of Paths, on the worker threads of Jobs when it is given */
    [[nodiscard]] static TArray<TOptional<uint64>> GetChangeStamps(TArrayView<const FString> Paths, class MJobSystem* Jobs);

    /** The file's size in bytes, or nothing when it does not exist */
    [[nodiscard]] static TOptional<uint64> GetFileSize(FStringView Path);

    /** How many seconds ago the file last changed, or nothing when it does not exist */
    [[nodiscard]] static TOptional<double> GetSecondsSinceChange(FStringView Path);

    /** The current working directory */
    [[nodiscard]] static FString GetCurrentDirectory();

    /** The directory of the operating system for temporary files */
    [[nodiscard]] static FString GetTempDirectory();
};
