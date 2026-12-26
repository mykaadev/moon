#include "Platform/Libraries/LPlatformShellLibrary.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Strings/Libraries/LWideTextLibrary.h"

#include "Platform/Libraries/LPlatformPathsLibrary.h"

#include <SDL3/SDL.h>
#include <string>

#if defined(_WIN32)
    #include <windows.h>
#endif

TResult<void> LPlatformShellLibrary::OpenUrl(FStringView Url)
{
    const FString Address(Url);
    if (!SDL_OpenURL(Address.GetCStr()))
    {
        return MakeError("Cannot open '{}': {}.", Url, SDL_GetError());
    }
    return {};
}

TResult<void> LPlatformShellLibrary::OpenFilesWithThisProgram(FStringView Extension, FStringView Description, FStringView Option)
{
    const FString Class = FString::Format("Moon.{}", Extension);
    const FString Program = LPlatformPathsLibrary::GetExecutablePath().Replace("/", "\\");
    ENGINE_RETURN_IF_ERROR(SetClassValue(FString::Format(".{}", Extension), Class));
    ENGINE_RETURN_IF_ERROR(SetClassValue(Class, Description));
    ENGINE_RETURN_IF_ERROR(SetClassValue(FString::Format("{}\\shell\\open\\command", Class), FString::Format("\"{}\" \"{}=%1\"", Program, Option)));
    return {};
}

TResult<void> LPlatformShellLibrary::SetClassValue([[maybe_unused]] FStringView Key, [[maybe_unused]] FStringView Value)
{
#if defined(_WIN32)
    const std::wstring WideKey = L"Software\\Classes\\" + LWideTextLibrary::FromUtf8(Key);
    const std::wstring WideValue = LWideTextLibrary::FromUtf8(Value);
    const DWORD Size = static_cast<DWORD>((WideValue.size() + 1) * sizeof(wchar_t));
    if (const LSTATUS Result = RegSetKeyValueW(HKEY_CURRENT_USER, WideKey.c_str(), nullptr, REG_SZ, WideValue.c_str(), Size); Result != ERROR_SUCCESS)
    {
        return MakeError("Cannot make Windows open '{}' files with this program: error {}.", Key, static_cast<int32>(Result));
    }
#endif
    return {};
}

bool LPlatformShellLibrary::HasProgramFor([[maybe_unused]] FStringView Extension)
{
#if defined(_WIN32)
    const std::wstring Key = L"." + LWideTextLibrary::FromUtf8(Extension);
    return RegGetValueW(HKEY_CLASSES_ROOT, Key.c_str(), nullptr, RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
#else
    return false;
#endif
}

TResult<void> LPlatformShellLibrary::OpenFile(FStringView Path)
{
    const FString Absolute = LPathLibrary::MakeAbsolute(Path);
    if (!LFileSystemLibrary::Exists(Absolute))
    {
        return MakeError("Cannot open '{}': it does not exist.", Path);
    }
    return OpenUrl(FString::Format("file://{}", Absolute));
}
