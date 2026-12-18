#include "Platform/Library/FPlatformShell.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"

#include "Platform/Library/FPlatformPaths.h"

#include <SDL3/SDL.h>
#include <string>

#if defined(_WIN32)
    #include <windows.h>
#endif

TResult<void> FPlatformShell::OpenUrl(FStringView Url)
{
    const FString Address(Url);
    if (!SDL_OpenURL(Address.GetCStr()))
    {
        return MakeError("Cannot open '{}': {}.", Url, SDL_GetError());
    }
    return {};
}

TResult<void> FPlatformShell::OpenFilesWithThisProgram(FStringView Extension, FStringView Description, FStringView Option)
{
    const FString Class = FString::Format("Moon.{}", Extension);
    const FString Program = FPlatformPaths::GetExecutablePath().Replace("/", "\\");
    ENGINE_RETURN_IF_ERROR(SetClassValue(FString::Format(".{}", Extension), Class));
    ENGINE_RETURN_IF_ERROR(SetClassValue(Class, Description));
    ENGINE_RETURN_IF_ERROR(SetClassValue(FString::Format("{}\\shell\\open\\command", Class), FString::Format("\"{}\" \"{}=%1\"", Program, Option)));
    return {};
}

TResult<void> FPlatformShell::SetClassValue([[maybe_unused]] FStringView Key, [[maybe_unused]] FStringView Value)
{
#if defined(_WIN32)
    const auto ToWide = [](FStringView Text)
    {
        std::wstring Wide(static_cast<size_t>(Text.Len()), L'\0');
        Wide.resize(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, Text.GetData(), Text.Len(), Wide.data(), Text.Len())));
        return Wide;
    };
    const std::wstring WideKey = L"Software\\Classes\\" + ToWide(Key);
    const std::wstring WideValue = ToWide(Value);
    const DWORD Size = static_cast<DWORD>((WideValue.size() + 1) * sizeof(wchar_t));
    if (const LSTATUS Result = RegSetKeyValueW(HKEY_CURRENT_USER, WideKey.c_str(), nullptr, REG_SZ, WideValue.c_str(), Size); Result != ERROR_SUCCESS)
    {
        return MakeError("Cannot make Windows open '{}' files with this program: error {}.", Key, static_cast<int32>(Result));
    }
#endif
    return {};
}

bool FPlatformShell::HasProgramFor([[maybe_unused]] FStringView Extension)
{
#if defined(_WIN32)
    const FString Key = FString::Format(".{}", Extension);
    return RegGetValueA(HKEY_CLASSES_ROOT, Key.GetCStr(), nullptr, RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
#else
    return false;
#endif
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
