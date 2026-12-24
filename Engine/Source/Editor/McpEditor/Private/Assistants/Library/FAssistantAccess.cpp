#include "Assistants/Library/FAssistantAccess.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Platform/MLocalPipe.h"

TOptional<EAssistantAccess> FAssistantAccess::Find(FStringView Name)
{
    for (int32 Index = 0; Index < static_cast<int32>(std::size(Names)); ++Index)
    {
        if (Names[Index].Equals(Name, ECaseSensitivity::Insensitive))
        {
            return static_cast<EAssistantAccess>(Index);
        }
    }
    return {};
}

EAssistantAccess FAssistantAccess::Load(FStringView ContentDirectory)
{
    const TResult<FString> File = GetFile(ContentDirectory);
    if (File.IsError() || !FFileSystem::IsFile(*File))
    {
        return EAssistantAccess::Off;
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(*File);
    const TOptional<EAssistantAccess> Access = Text.IsOk() ? Find(Text->View().TrimStartAndEnd()) : TOptional<EAssistantAccess>();
    return Access.IsSet() ? Access.GetValue() : EAssistantAccess::Off;
}

TResult<void> FAssistantAccess::Save(FStringView ContentDirectory, EAssistantAccess Access)
{
    const TResult<FString> File = GetFile(ContentDirectory);
    ENGINE_RETURN_IF_ERROR(File);
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FPath::GetDirectory(*File)));
    return FFileSystem::WriteTextFile(*File, FString::Format("{}\n", Names[static_cast<int32>(Access)]));
}

TResult<FString> FAssistantAccess::GetFile(FStringView ContentDirectory)
{
    const TResult<FString> UserData = FPlatformPaths::GetEngineUserDirectory();
    ENGINE_RETURN_IF_ERROR(UserData);
    return FPath::Combine(*UserData, FString::Format("Assistants/{}.txt", MLocalPipe::MakeName("access", ContentDirectory)));
}
