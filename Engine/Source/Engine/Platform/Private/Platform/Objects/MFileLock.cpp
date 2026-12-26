#include "Platform/Objects/MFileLock.h"

#include "Core/Strings/Libraries/LWideTextLibrary.h"

#if defined(_WIN32)
    #include <windows.h>
#endif

MFileLock::MFileLock(void* InHandle)
    : Handle(InHandle)
{
}

TResult<TUniquePtr<MFileLock>> MFileLock::Create([[maybe_unused]] FStringView Path)
{
#if defined(_WIN32)
    // Windows closes the handle when the program ends, and the file goes with it
    const HANDLE Opened = CreateFileW(LWideTextLibrary::FromUtf8(Path).c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (Opened == INVALID_HANDLE_VALUE)
    {
        return GetLastError() == ERROR_SHARING_VIOLATION ? MakeError("Another program holds '{}'.", Path)
                                                         : MakeError("The file '{}' cannot be locked.", Path);
    }
    return TUniquePtr<MFileLock>(new MFileLock(Opened));
#else
    return TUniquePtr<MFileLock>(new MFileLock(nullptr));
#endif
}

MFileLock::~MFileLock()
{
#if defined(_WIN32)
    CloseHandle(Handle);
#endif
}
