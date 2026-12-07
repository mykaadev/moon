#include "Platform/Library/FPlatformPaths.h"

#include "FileSystem/Library/FPath.h"

#include <SDL3/SDL.h>

FString FPlatformPaths::GetExecutableDirectory()
{
    const char* const BasePath = SDL_GetBasePath();
    return BasePath != nullptr ? FPath::Normalize(BasePath) : FString();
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
