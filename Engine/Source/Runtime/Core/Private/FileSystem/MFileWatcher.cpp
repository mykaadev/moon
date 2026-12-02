#include "FileSystem/MFileWatcher.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"

#include <chrono>

#if defined(__linux__)
#include <fcntl.h>
#include <sys/inotify.h>
#include <unistd.h>
#endif

TResult<TUniquePtr<MFileWatcher>> MFileWatcher::Create(FStringView Directory, bool bCompareStamps)
{
    if (!FFileSystem::IsDirectory(Directory))
    {
        return MakeError("Cannot watch '{}': it is not a folder.", Directory);
    }
    TUniquePtr<MFileWatcher> Watcher(new MFileWatcher(Directory));
    (void)bCompareStamps;
#if defined(__linux__)
    Watcher->Handle = bCompareStamps ? -1 : inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (Watcher->Handle >= 0)
    {
        Watcher->WatchFolders(Directory);
    }
#endif
    Watcher->Stamps = Watcher->TakeStamps();
    Watcher->ComparedAt = static_cast<uint64>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
    return Watcher;
}

MFileWatcher::MFileWatcher(FStringView InDirectory)
    : Directory(FPath::Normalize(InDirectory))
{
}

MFileWatcher::~MFileWatcher()
{
#if defined(__linux__)
    if (Handle >= 0)
    {
        close(Handle);
    }
#endif
}

TArray<FFileChange> MFileWatcher::Poll()
{
    TArray<FFileChange> Changes;
    if (Handle >= 0)
    {
        ReadEvents(Changes);
    }
    else
    {
        CompareStamps(Changes);
    }
    return Changes;
}

void MFileWatcher::WatchFolders(FStringView Folder)
{
#if defined(__linux__)
    static constexpr uint32 Events = IN_CLOSE_WRITE | IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO;
    const int32 Watch = inotify_add_watch(Handle, FString(Folder).GetCStr(), Events);
    if (Watch >= 0)
    {
        Folders.Add(Watch, FPath::Normalize(Folder));
    }
    if (const TResult<TArray<FString>> Inner = FFileSystem::ListDirectories(Folder); Inner.IsOk())
    {
        for (const FString& Child : Inner.GetValue())
        {
            WatchFolders(Child);
        }
    }
#else
    (void)Folder;
#endif
}

TMap<FString, uint64> MFileWatcher::TakeStamps() const
{
    TMap<FString, uint64> Taken;
    if (const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Directory, true); Files.IsOk())
    {
        for (const FString& File : Files.GetValue())
        {
            const FString Path = FPath::Normalize(File);
            Taken.Add(Path, Handle >= 0 ? 0 : FFileSystem::GetChangeStamp(Path).Get(0));
        }
    }
    return Taken;
}

void MFileWatcher::ReadEvents(TArray<FFileChange>& Changes)
{
#if defined(__linux__)
    alignas(inotify_event) char Buffer[16384];
    while (true)
    {
        const ssize_t Read = read(Handle, Buffer, sizeof(Buffer));
        if (Read <= 0)
        {
            break;
        }
        for (ssize_t Offset = 0; Offset < Read;)
        {
            const inotify_event* const Event = reinterpret_cast<const inotify_event*>(Buffer + Offset);
            Offset += static_cast<ssize_t>(sizeof(inotify_event) + Event->len);
            const FString* const Folder = Folders.Find(Event->wd);
            if (Folder == nullptr || Event->len == 0)
            {
                continue;
            }
            const FString Path = FPath::Combine(*Folder, FStringView(Event->name));

            // A new folder is watched too, and its files are new
            if ((Event->mask & IN_ISDIR) != 0)
            {
                if ((Event->mask & (IN_CREATE | IN_MOVED_TO)) != 0)
                {
                    WatchFolders(Path);
                    if (const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Path, true); Files.IsOk())
                    {
                        for (const FString& File : Files.GetValue())
                        {
                            Stamps.Add(FPath::Normalize(File), 0);
                            AddChange(Changes, FPath::Normalize(File), EFileChange::Added);
                        }
                    }
                }
                continue;
            }

            // A file: a new one, one that took a known file's place, one written, or one gone
            if ((Event->mask & (IN_DELETE | IN_MOVED_FROM)) != 0)
            {
                Stamps.Remove(Path);
                AddChange(Changes, Path, EFileChange::Removed);
            }
            else if ((Event->mask & (IN_CREATE | IN_MOVED_TO)) != 0)
            {
                const bool bKnown = Stamps.Contains(Path);
                Stamps.Add(Path, 0);
                AddChange(Changes, Path, bKnown ? EFileChange::Modified : EFileChange::Added);
            }
            else if ((Event->mask & IN_CLOSE_WRITE) != 0)
            {
                AddChange(Changes, Path, EFileChange::Modified);
            }
        }
    }
#else
    (void)Changes;
#endif
}

void MFileWatcher::CompareStamps(TArray<FFileChange>& Changes)
{
    // Listing every file costs, so it happens at most once a second
    const uint64 Now = static_cast<uint64>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
    if (Now - ComparedAt < 1'000'000'000ull)
    {
        return;
    }
    ComparedAt = Now;
    const TMap<FString, uint64> Current = TakeStamps();
    for (const auto& [Path, Stamp] : Current)
    {
        const uint64* const Before = Stamps.Find(Path);
        if (Before == nullptr)
        {
            AddChange(Changes, Path, EFileChange::Added);
        }
        else if (*Before != Stamp)
        {
            AddChange(Changes, Path, EFileChange::Modified);
        }
    }
    for (const auto& [Path, Stamp] : Stamps)
    {
        if (!Current.Contains(Path))
        {
            AddChange(Changes, Path, EFileChange::Removed);
        }
    }
    Stamps = Current;
}

void MFileWatcher::AddChange(TArray<FFileChange>& Changes, FStringView Path, EFileChange Change)
{
    for (int32 Index = 0; Index < Changes.Num(); ++Index)
    {
        if (Changes[Index].Path != Path)
        {
            continue;
        }

        // A file that came and went in one poll never was; one that came and changed came
        const EFileChange Earlier = Changes[Index].Change;
        if (Earlier == EFileChange::Added && Change == EFileChange::Removed)
        {
            Changes.RemoveAt(Index);
        }
        else if (!(Earlier == EFileChange::Added && Change == EFileChange::Modified))
        {
            Changes[Index].Change = Earlier == EFileChange::Removed && Change != EFileChange::Removed ? EFileChange::Modified : Change;
        }
        return;
    }
    Changes.Add({.Path = FString(Path), .Change = Change});
}
