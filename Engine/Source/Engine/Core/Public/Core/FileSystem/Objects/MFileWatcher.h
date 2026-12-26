#pragma once

#include "Core/CoreMinimal.h"
#include "Core/FileSystem/Types/FileSystemTypes.h"

// Watches a folder tree for added, changed or removed files; poll from one thread
class MFileWatcher final
{
public: // Functions
    /** Starts watching Directory and subfolders */
    [[nodiscard]] static TResult<TUniquePtr<MFileWatcher>> Create(FStringView Directory, bool bCompareStamps = false);

    /** Stops watching */
    ~MFileWatcher();

    MFileWatcher(const MFileWatcher&) = delete;
    MFileWatcher& operator=(const MFileWatcher&) = delete;

    /** The changes since the last Poll, one per file, in the order they were seen */
    [[nodiscard]] TArray<FFileChange> Poll();

    /** Makes the next Poll find all changes so far, instead of waiting for files to be written whole or up to a second */
    void CompareSoon() { ComparedAt = 0; }

    /** The watched folder */
    [[nodiscard]] const FString& GetDirectory() const { return Directory; }

    /** True when the system reports changes; false when the watcher compares stamps */
    [[nodiscard]] bool UsesSystemEvents() const;

private:
    // A path where the system reported something, until it is quiet there
    struct FTouched final
    {
        /** When the last event came, in nanoseconds of a steady clock */
        uint64 SeenAt = 0;

        /** Its place among the touched paths */
        uint64 Order = 0;

        /** True when a file or folder appeared there */
        bool bAppeared = false;
    };

    /** A watcher of InDirectory */
    explicit MFileWatcher(FStringView InDirectory);

    /** Watches Folder and each folder under it with the system's events */
    void WatchFolders(FStringView Folder);

    /** Watches Folder, which just appeared, and adds each file in it to Changes as new */
    void AddFolder(FStringView Folder, TArray<FFileChange>& Changes);

    /** The stamp of every file under Folder, by path */
    [[nodiscard]] TMap<FString, uint64> TakeStamps(FStringView Folder) const;

    /** Reads the system's events into Changes */
    void ReadEvents(TArray<FFileChange>& Changes);

    /** Reads the events of Windows, and adds what changed at the paths that are quiet again to Changes */
    void ReadFolderEvents(TArray<FFileChange>& Changes);

    /** Compares what is at Path now with what was known, into Changes */
    void CheckPath(FStringView Path, bool bAppeared, TArray<FFileChange>& Changes);

    /** Compares the files' stamps with the last ones once a second, into Changes */
    void CompareStamps(TArray<FFileChange>& Changes);

    /** Compares the stamps of the files under Folder with the last ones, into Changes, but not of files that are touched */
    void CompareFolder(FStringView Folder, TArray<FFileChange>& Changes);

    /** Adds the change of Path to Changes, merged with an earlier change of the same file */
    void AddChange(TArray<FFileChange>& Changes, FStringView Path, EFileChange Change);

private: // Variables
    /** The watched folder */
    FString Directory;

    /** The watch handle of Linux, or -1 without one */
    int32 Handle = -1;

    /** The events of Windows, or null without them */
    TUniquePtr<class MFolderEvents> Events;

    /** The paths with events of Windows that are not looked at yet */
    TMap<FString, FTouched> Touched;

    /** How many paths were touched so far */
    uint64 TouchedCount = 0;

    /** The folder of each of the system's watches, by its number */
    TMap<int32, FString> Folders;

    /** The files known to exist, with their stamps when the watcher compares them */
    TMap<FString, uint64> Stamps;

    /** The place of each file in the changes of the running Poll; empty between polls */
    TMap<FString, int32> ChangePlaces;

    /** When the stamps were last compared, in nanoseconds of a steady clock */
    uint64 ComparedAt = 0;
};
