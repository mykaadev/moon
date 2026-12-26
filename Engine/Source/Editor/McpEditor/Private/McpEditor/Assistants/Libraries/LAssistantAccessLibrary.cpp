#include "McpEditor/Assistants/Libraries/LAssistantAccessLibrary.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"
#include "Platform/Objects/MLocalPipe.h"

TOptional<EAssistantAccess> LAssistantAccessLibrary::Find(FStringView Name)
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

EAssistantAccess LAssistantAccessLibrary::Load(FStringView ContentDirectory)
{
    const TResult<FString> File = GetFile(ContentDirectory);
    if (File.IsError() || !LFileSystemLibrary::IsFile(*File))
    {
        return EAssistantAccess::Off;
    }
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(*File);
    const TOptional<EAssistantAccess> Access = Text.IsOk() ? Find(Text->View().TrimStartAndEnd()) : TOptional<EAssistantAccess>();
    return Access.IsSet() ? Access.GetValue() : EAssistantAccess::Off;
}

TResult<void> LAssistantAccessLibrary::Save(FStringView ContentDirectory, EAssistantAccess Access)
{
    const TResult<FString> File = GetFile(ContentDirectory);
    ENGINE_RETURN_IF_ERROR(File);
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(*File)));
    return LFileSystemLibrary::WriteTextFile(*File, FString::Format("{}\n", Names[static_cast<int32>(Access)]));
}

TResult<FString> LAssistantAccessLibrary::GetFile(FStringView ContentDirectory)
{
    const TResult<FString> UserData = LPlatformPathsLibrary::GetEngineUserDirectory();
    ENGINE_RETURN_IF_ERROR(UserData);
    return LPathLibrary::Combine(*UserData, FString::Format("Assistants/{}.txt", MLocalPipe::MakeName("access", ContentDirectory)));
}
