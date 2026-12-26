#include "Platform/Libraries/LPlatformPathsLibrary.h"

#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Strings/Libraries/LWideTextLibrary.h"

#include <SDL3/SDL.h>

#if defined(_WIN32)
    #include <windows.h>
#else
    #include <unistd.h>
#endif

FString LPlatformPathsLibrary::GetExecutableDirectory()
{
    const char* const BasePath = SDL_GetBasePath();
    return BasePath != nullptr ? LPathLibrary::Normalize(BasePath) : FString();
}

FString LPlatformPathsLibrary::GetExecutablePath()
{
#if defined(_WIN32)
    wchar_t Wide[MAX_PATH * 4] = {};
    const DWORD WideLength = GetModuleFileNameW(nullptr, Wide, static_cast<DWORD>(std::size(Wide)));
    if (WideLength == 0 || WideLength >= std::size(Wide))
    {
        return FString();
    }
    return LPathLibrary::Normalize(LWideTextLibrary::ToUtf8(std::wstring_view(Wide, WideLength)));
#else
    char Path[4096] = {};
    const ssize_t Length = readlink("/proc/self/exe", Path, sizeof(Path) - 1);
    return Length > 0 ? LPathLibrary::Normalize(FStringView(Path, static_cast<int32>(Length))) : FString();
#endif
}

TResult<FString> LPlatformPathsLibrary::GetUserDataDirectory(FStringView ApplicationName)
{
    const FString Name(ApplicationName);
    char* const PrefPath = SDL_GetPrefPath(nullptr, Name.GetCStr());
    if (PrefPath == nullptr)
    {
        return MakeError("Cannot find a user data directory: {}.", SDL_GetError());
    }
    FString Directory = LPathLibrary::Normalize(PrefPath);
    SDL_free(PrefPath);
    return Directory;
}

FString LPlatformPathsLibrary::GetHomeDirectory()
{
    const char* const Home = SDL_GetUserFolder(SDL_FOLDER_HOME);
    return Home != nullptr ? LPathLibrary::Normalize(Home) : FString();
}

FStringView LPlatformPathsLibrary::GetPlatformName()
{
    return SDL_GetPlatform();
}

FString LPlatformPathsLibrary::GetExecutableFileName(FStringView BaseName)
{
#if defined(_WIN32)
    return FString::Format("{}.exe", BaseName);
#else
    return FString(BaseName);
#endif
}
