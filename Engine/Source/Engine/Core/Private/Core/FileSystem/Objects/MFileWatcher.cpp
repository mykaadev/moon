#include "Core/FileSystem/Objects/MFileWatcher.h"

#include "Core/FileSystem/Libraries/LFileStampsLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/FileSystem/Objects/MFolderEvents.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"

#if defined(__linux__)
    #include <fcntl.h>
    #include <sys/inotify.h>
    #include <unistd.h>
#endif

TResult<TUniquePtr<MFileWatcher>> MFileWatcher::Create(FStringView Directory, bool bCompareStamps)
{
    if (!LFileSystemLibrary::IsDirectory(Directory))
    {
        return MakeError("Cannot watch '{}': it is not a folder.", Directory);
    }
    TUniquePtr<MFileWatcher> Watcher(new MFileWatcher(Directory));
    if (!bCompareStamps)
    {
        Watcher->Events = MFolderEvents::Create(Watcher->Directory);
    }
#if defined(__linux__)
    Watcher->Handle = bCompareStamps ? -1 : inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (Watcher->Handle >= 0)
    {
        Watcher->WatchFolders(Directory);
    }
#endif
    Watcher->Stamps = Watcher->TakeStamps(Watcher->Directory);
    Watcher->ComparedAt = LSystemLibrary::GetMonotonicNanoseconds();
    return Watcher;
}

MFileWatcher::MFileWatcher(FStringView InDirectory)
    : Directory(LPathLibrary::Normalize(InDirectory))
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
    else if (Events.IsValid())
    {
        ReadFolderEvents(Changes);
    }
    else
    {
        CompareStamps(Changes);
    }

    if (!Changes.IsEmpty())
    {
        // AddChange leaves an entry without a path for a file that came and went
        Changes.RemoveAll([](const FFileChange& Each)
        {
            return Each.Path.IsEmpty();
        });
        ChangePlaces.Clear();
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
        Folders.Add(Watch, LPathLibrary::Normalize(Folder));
    }
    if (const TResult<TArray<FString>> Inner = LFileSystemLibrary::ListDirectories(Folder); Inner.IsOk())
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

void MFileWatcher::AddFolder(FStringView Folder, TArray<FFileChange>& Changes)
{
    WatchFolders(Folder);
    const TResult<TArray<FString>> Files = LFileSystemLibrary::ListFiles(Folder, true);
    if (Files.IsError())
    {
        return;
    }
    for (const FString& File : Files.GetValue())
    {
        const FString Path = LPathLibrary::Normalize(File);
        Stamps.Add(Path, 0);
        AddChange(Changes, Path, EFileChange::Added);
    }
}

bool MFileWatcher::UsesSystemEvents() const
{
    return Handle >= 0 || Events.IsValid();
}

TMap<FString, uint64> MFileWatcher::TakeStamps(FStringView Folder) const
{
    TMap<FString, uint64> Taken;
    if (Handle < 0)
    {
        LFileStampsLibrary::List(Folder, Taken);
    }
    else if (const TResult<TArray<FString>> Files = LFileSystemLibrary::ListFiles(Folder, true); Files.IsOk())
    {
        for (const FString& File : Files.GetValue())
        {
            Taken.Add(LPathLibrary::Normalize(File), 0);
        }
    }
    return Taken;
}

void MFileWatcher::ReadFolderEvents(TArray<FFileChange>& Changes)
{
    // Without events, all is compared from now on, first what the last events missed
    const uint64 Now = LSystemLibrary::GetMonotonicNanoseconds();
    TArray<FFolderEvent> New;
    if (!Events->Read(New))
    {
        Events.Reset();
        Touched.Clear();
        ComparedAt = 0;
        CompareStamps(Changes);
        return;
    }
    for (const FFolderEvent& Event : New)
    {
        FTouched& Path = Touched.FindOrAdd(Event.Path);
        Path.Order = Path.Order == 0 ? ++TouchedCount : Path.Order;
        Path.SeenAt = Now;
        Path.bAppeared = Path.bAppeared || Event.bAppeared;
    }
    if (Touched.IsEmpty())
    {
        ComparedAt = Now;
        return;
    }

    // A program that writes a file in parts is left to finish, unless somebody wants all changes now
    static constexpr uint64 QuietTime = 100'000'000ull;
    TArray<FString> Ready;
    for (const auto& [Path, Touch] : Touched)
    {
        if (ComparedAt == 0 || Now - Touch.SeenAt >= QuietTime)
        {
            Ready.Add(Path);
        }
    }
    ComparedAt = Now;
    Ready.Sort([this](const FString& A, const FString& B)
    {
        return Touched.Find(A)->Order < Touched.Find(B)->Order;
    });
    for (const FString& Path : Ready)
    {
        const bool bAppeared = Touched.Find(Path)->bAppeared;
        Touched.Remove(Path);
        CheckPath(Path, bAppeared, Changes);
    }
}

void MFileWatcher::CheckPath(FStringView Path, bool bAppeared, TArray<FFileChange>& Changes)
{
    // Events only say where to look: what is there now decides
    const FString Key(Path);
    const FFileState State = LFileStampsLibrary::Find(Path);
    const uint64* const Before = Stamps.Find(Key);
    if (State.bExists && !State.bFolder)
    {
        if (Before == nullptr || *Before != State.Stamp)
        {
            AddChange(Changes, Path, Before == nullptr ? EFileChange::Added : EFileChange::Modified);
            Stamps.Add(Key, State.Stamp);
        }
    }
    else if (Before != nullptr)
    {
        AddChange(Changes, Path, EFileChange::Removed);
        Stamps.Remove(Key);
    }
    else if (!State.bExists || bAppeared)
    {
        // A folder that came, went or got another name has one event for all that is in it
        CompareFolder(Path, Changes);
    }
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
            const FString Path = LPathLibrary::Combine(*Folder, FStringView(Event->name));

            // A new folder is watched too, and its files are new
            if ((Event->mask & IN_ISDIR) != 0)
            {
                if ((Event->mask & (IN_CREATE | IN_MOVED_TO)) != 0)
                {
                    AddFolder(Path, Changes);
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
    const uint64 Now = LSystemLibrary::GetMonotonicNanoseconds();
    if (Now - ComparedAt < 1'000'000'000ull)
    {
        return;
    }
    ComparedAt = Now;
    CompareFolder(Directory, Changes);
}

void MFileWatcher::CompareFolder(FStringView Folder, TArray<FFileChange>& Changes)
{
    const TMap<FString, uint64> Current = TakeStamps(Folder);
    for (const auto& [Path, Stamp] : Current)
    {
        // A file with events of its own is looked at when it is quiet, as it may be half written
        const uint64* const Before = Stamps.Find(Path);
        if (Touched.Contains(Path) || (Before != nullptr && *Before == Stamp))
        {
            continue;
        }
        AddChange(Changes, Path, Before == nullptr ? EFileChange::Added : EFileChange::Modified);
        Stamps.Add(Path, Stamp);
    }
    const FString Inside = FString::Format("{}/", Folder);
    TArray<FString> Gone;
    for (const auto& [Path, Stamp] : Stamps)
    {
        if (Path.StartsWith(Inside) && !Current.Contains(Path) && !Touched.Contains(Path))
        {
            Gone.Add(Path);
        }
    }
    for (const FString& Path : Gone)
    {
        AddChange(Changes, Path, EFileChange::Removed);
        Stamps.Remove(Path);
    }
}

void MFileWatcher::AddChange(TArray<FFileChange>& Changes, FStringView Path, EFileChange Change)
{
    const FString Key(Path);
    const int32* const Place = ChangePlaces.Find(Key);
    if (Place == nullptr)
    {
        ChangePlaces.Add(Key, Changes.Num());
        FFileChange NewChange;
        NewChange.Path = Key;
        NewChange.Change = Change;
        Changes.Add(MoveTemp(NewChange));
        return;
    }

    // A file that came and went in one poll never was; one that came and changed came
    FFileChange& Known = Changes[*Place];
    if (Known.Change == EFileChange::Added && Change == EFileChange::Removed)
    {
        // The entry stays until the end of the poll, so that the places of the others do
        Known.Path.Clear();
        ChangePlaces.Remove(Key);
    }
    else if (!(Known.Change == EFileChange::Added && Change == EFileChange::Modified))
    {
        Known.Change = Known.Change == EFileChange::Removed && Change != EFileChange::Removed ? EFileChange::Modified : Change;
    }
}
