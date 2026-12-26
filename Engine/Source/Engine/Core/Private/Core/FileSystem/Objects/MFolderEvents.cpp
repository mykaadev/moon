#include "Core/FileSystem/Objects/MFolderEvents.h"

#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/FileSystem/Libraries/LStdPathConversionLibrary.h"

#if defined(_WIN32)
    #include <windows.h>

struct MFolderEvents::FState final
{
    /** The folder, open for its events */
    HANDLE Folder = INVALID_HANDLE_VALUE;

    /** The request that is under way */
    OVERLAPPED Request = {};

    /** True while the system may write into Buffer */
    bool bWaiting = false;

    /** Where the system writes the events; more than this does not work over a network */
    alignas(DWORD) uint8 Buffer[65536];
};
#else
struct MFolderEvents::FState final
{
};
#endif

TUniquePtr<MFolderEvents> MFolderEvents::Create([[maybe_unused]] FStringView Directory)
{
#if defined(_WIN32)
    TUniquePtr<MFolderEvents> Events(new MFolderEvents(Directory));
    static constexpr DWORD Share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    Events->State->Folder = CreateFileW(LStdPathConversionLibrary::ToStdPath(Directory).c_str(), FILE_LIST_DIRECTORY, Share, nullptr, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
    if (Events->State->Folder != INVALID_HANDLE_VALUE && Events->Start())
    {
        return Events;
    }
#endif
    return nullptr;
}

MFolderEvents::MFolderEvents(FStringView InDirectory)
    : Directory(InDirectory)
    , State(MakeUnique<FState>())
{
}

MFolderEvents::~MFolderEvents()
{
#if defined(_WIN32)
    if (State->bWaiting)
    {
        // The system lets go of the buffer before it is freed
        DWORD Bytes = 0;
        CancelIoEx(State->Folder, &State->Request);
        GetOverlappedResult(State->Folder, &State->Request, &Bytes, TRUE);
    }
    if (State->Folder != INVALID_HANDLE_VALUE)
    {
        CloseHandle(State->Folder);
    }
#endif
}

bool MFolderEvents::Start()
{
#if defined(_WIN32)
    static constexpr DWORD Kinds = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE;
    State->Request = {};
    State->bWaiting = ReadDirectoryChangesW(State->Folder, State->Buffer, sizeof(State->Buffer), TRUE, Kinds, nullptr, &State->Request, nullptr) != 0;
    return State->bWaiting;
#else
    return false;
#endif
}

bool MFolderEvents::Read([[maybe_unused]] TArray<FFolderEvent>& OutEvents)
{
#if defined(_WIN32)
    while (true)
    {
        DWORD Bytes = 0;
        if (GetOverlappedResult(State->Folder, &State->Request, &Bytes, FALSE) == 0)
        {
            const DWORD Error = GetLastError();
            if (Error == ERROR_IO_INCOMPLETE)
            {
                return true;
            }
            State->bWaiting = false;

            // More happened than fits, or the thread that asked has ended: events were lost, and more will come
            if (Error != ERROR_NOTIFY_ENUM_DIR && Error != ERROR_OPERATION_ABORTED)
            {
                return false;
            }
            Bytes = 0;
        }
        State->bWaiting = false;
        if (Bytes == 0)
        {
            FFolderEvent All;
            All.Path = Directory;
            All.bAppeared = true;
            OutEvents.Add(MoveTemp(All));
        }
        for (DWORD Offset = 0; Offset < Bytes;)
        {
            const FILE_NOTIFY_INFORMATION& Info = *reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(State->Buffer + Offset);
            const std::wstring_view Name(Info.FileName, Info.FileNameLength / sizeof(wchar_t));
            FFolderEvent Event;
            Event.Path = LPathLibrary::Combine(Directory, LStdPathConversionLibrary::FromStdPath(std::filesystem::path(Name)));
            Event.bAppeared = Info.Action == FILE_ACTION_ADDED || Info.Action == FILE_ACTION_RENAMED_NEW_NAME;
            OutEvents.Add(MoveTemp(Event));
            Offset = Info.NextEntryOffset != 0 ? Offset + Info.NextEntryOffset : Bytes;
        }
        if (!Start())
        {
            return false;
        }
    }
#else
    return false;
#endif
}
