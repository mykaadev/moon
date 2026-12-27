#pragma once

#include "Core/CoreMinimal.h"

// The packed files that stand for files on the disk: LFileSystemLibrary looks in them first, so whatever reads a file finds it there
class LPackedFilesLibrary final
{
public: // Types
    /** A file in a mounted packed file */
    struct FPlace final
    {
        /** The packed file, and the number of the file there */
        const class MPackedFile* Pack = nullptr;
        int32 Entry = 0;
    };

public: // Functions
    LPackedFilesLibrary() = delete;

    /** Puts the files of Pack in the folder Folder. A later one wins over those before it. Main thread only, while nothing loads */
    static void Mount(TSharedPtr<const MPackedFile> Pack, FStringView Folder);

    /** Takes every packed file away again. Main thread only, while nothing loads */
    static void UnmountAll();

    /** True when one is mounted; without, files are looked for on the disk alone */
    [[nodiscard]] static bool IsAnyMounted();

    /** True when one that is called Name is mounted, whatever its capitals */
    [[nodiscard]] static bool IsMounted(FStringView Name);

    /** What the mounted ones are called, in the order in which they came */
    [[nodiscard]] static TArray<FString> GetNames();

    /** The file at Path in a mounted one, or nothing */
    [[nodiscard]] static TOptional<FPlace> Find(FStringView Path);

    /** True when a mounted one has files in the folder Path, or below it */
    [[nodiscard]] static bool HasFolder(FStringView Path);

    /** Adds the files of Directory in the mounted ones to OutFiles, with full paths, and those in folders below it when bRecursive;
     * true when one has the folder */
    static bool AddFiles(FStringView Directory, bool bRecursive, TArray<FString>& OutFiles);

    /** The same for the folders directly in Directory */
    static bool AddFolders(FStringView Directory, TArray<FString>& OutFolders);

private: // Types
    /** A packed file and the folder that it stands for */
    struct FMount;

private: // Functions
    /** The mounted ones, the last first */
    [[nodiscard]] static TArray<FMount>& GetMounts();

    /** The path of Path from the folder of Mount, or nothing when it is not in there */
    [[nodiscard]] static TOptional<FString> GetInside(const FMount& Mount, FStringView Path);

    /** The number of the first file of Mount whose path is not before Start */
    [[nodiscard]] static int32 FindFirst(const FMount& Mount, FStringView Start);

    /** Runs Work for each file of Mount below Inside, the path of a folder there */
    static void ForEach(const FMount& Mount, FStringView Inside, const TFunction<void(FStringView Rest)>& Work);
};
