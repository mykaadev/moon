#include "Platform/Library/FPlatformPaths.h"

#include "FileSystem/Library/FPath.h"

#include <SDL3/SDL.h>

#if defined(_WIN32)
    #include <windows.h>
#else
    #include <unistd.h>
#endif

FString FPlatformPaths::GetExecutableDirectory()
{
    const char* const BasePath = SDL_GetBasePath();
    return BasePath != nullptr ? FPath::Normalize(BasePath) : FString();
}

FString FPlatformPaths::GetExecutablePath()
{
#if defined(_WIN32)
    wchar_t Wide[MAX_PATH * 4] = {};
    const DWORD WideLength = GetModuleFileNameW(nullptr, Wide, static_cast<DWORD>(std::size(Wide)));
    if (WideLength == 0 || WideLength >= std::size(Wide))
    {
        return FString();
    }
    char Utf8[MAX_PATH * 12] = {};
    const int32 Length = WideCharToMultiByte(CP_UTF8, 0, Wide, static_cast<int>(WideLength), Utf8, static_cast<int>(std::size(Utf8)), nullptr, nullptr);
    return Length > 0 ? FPath::Normalize(FStringView(Utf8, Length)) : FString();
#else
    char Path[4096] = {};
    const ssize_t Length = readlink("/proc/self/exe", Path, sizeof(Path) - 1);
    return Length > 0 ? FPath::Normalize(FStringView(Path, static_cast<int32>(Length))) : FString();
#endif
}

TResult<FString> FPlatformPaths::GetUserDataDirectory(FStringView ApplicationName)
{
    const FString Name(ApplicationName);
    char* const PrefPath = SDL_GetPrefPath(nullptr, Name.GetCStr());
    if (PrefPath == nullptr)
    {
        return MakeError("Cannot find a user data directory: {}.", SDL_GetError());
    }
    FString Directory = FPath::Normalize(PrefPath);
    SDL_free(PrefPath);
    return Directory;
}

FString FPlatformPaths::GetHomeDirectory()
{
    const char* const Home = SDL_GetUserFolder(SDL_FOLDER_HOME);
    return Home != nullptr ? FPath::Normalize(Home) : FString();
}

FStringView FPlatformPaths::GetPlatformName()
{
    return SDL_GetPlatform();
}

FString FPlatformPaths::GetExecutableFileName(FStringView BaseName)
{
#if defined(_WIN32)
    return FString::Format("{}.exe", BaseName);
#else
    return FString(BaseName);
#endif
}
