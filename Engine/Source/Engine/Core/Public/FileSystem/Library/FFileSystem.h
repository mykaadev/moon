#pragma once

#include "Containers/TArray.h"
#include "Containers/TArrayView.h"
#include "Misc/TResult.h"
#include "Strings/FString.h"
#include "Strings/FStringView.h"

// Reads, writes and inspects files and directories. Paths are UTF-8 with '/'
// separators. An operation that can fail returns a TResult with a readable message;
// none of them throw
//
//     TResult<FString> Text = FFileSystem::ReadTextFile("Content/Notes.txt");
class FFileSystem final
{
public: // Functions
    FFileSystem() = delete;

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

    /**
     * Replaces the contents of the file with Text, creating its folder when it is missing. The new contents go to a
     * temporary file first, which then replaces the file, so a crash never leaves a half-written file
     */
    static TResult<void> WriteTextFile(FStringView Path, FStringView Text);

    /** Replaces the contents of the file with Bytes, through a temporary file as WriteTextFile does */
    static TResult<void> WriteBinaryFile(FStringView Path, TArrayView<const uint8> Bytes);

    /** Reads a whole file as bytes, such as an image or a font */
    [[nodiscard]] static TResult<TArray<uint8>> ReadBinaryFile(FStringView Path);

    /** Copies a file, and replaces Destination when it exists */
    static TResult<void> CopyFile(FStringView Source, FStringView Destination);

    /** Copies the directory Source with everything in it to Destination, making its parents. Fails when Destination
     *  exists */
    static TResult<void> CopyDirectory(FStringView Source, FStringView Destination);

    /** Moves or renames the file or directory Source to Destination, whose directory must exist. Fails when Destination exists */
    static TResult<void> Move(FStringView Source, FStringView Destination);

    /** Moves the file Source over Destination in one step, replacing it when it exists */
    static TResult<void> Replace(FStringView Source, FStringView Destination);

    /** Deletes a directory and everything in it. Succeeds when it does not exist */
    static TResult<void> DeleteDirectoryRecursively(FStringView Path);

    /** Deletes a file. Succeeds when it does not exist */
    static TResult<void> DeleteFile(FStringView Path);

    /** Full paths of the files in Directory, sorted. With bRecursive, also the files in every subdirectory */
    [[nodiscard]] static TResult<TArray<FString>> ListFiles(FStringView Directory, bool bRecursive = false);

    /** Full paths of the directories directly in Directory, sorted */
    [[nodiscard]] static TResult<TArray<FString>> ListDirectories(FStringView Directory);

    /** A stamp of the file's last change, its modification time and size together, or nothing when it does not exist. Two stamps differ when the file changed between them */
    [[nodiscard]] static TOptional<uint64> GetChangeStamp(FStringView Path);

    /** The file's size in bytes, or nothing when it does not exist */
    [[nodiscard]] static TOptional<uint64> GetFileSize(FStringView Path);

    /** How many seconds ago the file last changed, or nothing when it does not exist */
    [[nodiscard]] static TOptional<double> GetSecondsSinceChange(FStringView Path);

    /** The current working directory */
    [[nodiscard]] static FString GetCurrentDirectory();

    /** The directory of the operating system for temporary files */
    [[nodiscard]] static FString GetTempDirectory();
};
