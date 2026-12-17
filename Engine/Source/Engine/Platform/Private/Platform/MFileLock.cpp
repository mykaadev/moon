#include "Platform/MFileLock.h"

#include <string>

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
    std::wstring Wide(static_cast<size_t>(Path.Len()), L'\0');
    Wide.resize(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, Path.GetData(), Path.Len(), Wide.data(), Path.Len())));
    const HANDLE Opened = CreateFileW(Wide.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (Opened == INVALID_HANDLE_VALUE)
    {
        return MakeError("Another program holds '{}'.", Path);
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
