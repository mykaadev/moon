#include "Platform/PlatformShell.h"

#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"

#include <SDL3/SDL.h>

TResult<void> FPlatformShell::OpenUrl(FStringView Url)
{
    const FString Address(Url);
    if (!SDL_OpenURL(Address.GetCStr()))
    {
        return MakeError("Cannot open '{}': {}.", Url, SDL_GetError());
    }
    return {};
}

TResult<void> FPlatformShell::OpenFile(FStringView Path)
{
    const FString Absolute = FPath::MakeAbsolute(Path);
    if (!FFileSystem::Exists(Absolute))
    {
        return MakeError("Cannot open '{}': it does not exist.", Path);
    }
    return OpenUrl(FString::Format("file://{}", Absolute));
}
