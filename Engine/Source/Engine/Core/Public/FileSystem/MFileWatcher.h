#pragma once

#include "CoreMinimal.h"
#include "FileSystem/FileSystemTypes.h"

// Watches a folder and everything under it for files that are added, changed or removed.
// On Linux the system tells it (inotify), and a change shows at the next Poll; elsewhere it
// compares the files' stamps at most once a second. Poll from one thread, such as once a frame
//
//     TResult<TUniquePtr<MFileWatcher>> Watcher = MFileWatcher::Create(ContentDirectory);
//     for (const FFileChange& Change : Watcher.GetValue()->Poll()) { ... }
class MFileWatcher final
{
public: // Functions
    /** Starts watching Directory and its subfolders; with bCompareStamps, by comparing stamps even where the system can report changes */
    [[nodiscard]] static TResult<TUniquePtr<MFileWatcher>> Create(FStringView Directory, bool bCompareStamps = false);

    /** Stops watching */
    ~MFileWatcher();

    MFileWatcher(const MFileWatcher&) = delete;
    MFileWatcher& operator=(const MFileWatcher&) = delete;

    /** The changes since the last Poll, one per file, in the order they were seen */
    [[nodiscard]] TArray<FFileChange> Poll();

    /** Has the next Poll find what changed until now, instead of up to a second later; for a program that just wrote a
     *  file itself */
    void CompareSoon() { ComparedAt = 0; }

    /** The watched folder */
    [[nodiscard]] const FString& GetDirectory() const { return Directory; }

    /** True when the system reports changes; false when the watcher compares stamps */
    [[nodiscard]] bool UsesSystemEvents() const { return Handle >= 0; }

private:
    /** A watcher of InDirectory */
    explicit MFileWatcher(FStringView InDirectory);

    /** Watches Folder and each folder under it with the system's events */
    void WatchFolders(FStringView Folder);

    /** Watches Folder, which just appeared, and adds each file in it to Changes as new */
    void AddFolder(FStringView Folder, TArray<FFileChange>& Changes);

    /** The stamp of every file under the watched folder, by path */
    [[nodiscard]] TMap<FString, uint64> TakeStamps() const;

    /** Reads the system's events into Changes */
    void ReadEvents(TArray<FFileChange>& Changes);

    /** Compares the files' stamps with the last ones, into Changes */
    void CompareStamps(TArray<FFileChange>& Changes);

    /** Adds the change of Path to Changes, merged with an earlier change of the same file */
    static void AddChange(TArray<FFileChange>& Changes, FStringView Path, EFileChange Change);

private: // Variables
    /** The watched folder */
    FString Directory;

    /** The system's watch handle, or -1 when the watcher compares stamps */
    int32 Handle = -1;

    /** The folder of each of the system's watches, by its number */
    TMap<int32, FString> Folders;

    /** The files known to exist, with their stamps when the watcher compares them */
    TMap<FString, uint64> Stamps;

    /** When the stamps were last compared, in nanoseconds of a steady clock */
    uint64 ComparedAt = 0;
};
