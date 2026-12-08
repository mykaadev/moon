#include "Common/Library/FEditorUserFiles.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Platform/Library/FPlatformPaths.h"

TResult<FString> FEditorUserFiles::GetFile(FStringView Folder, FStringView ProjectName)
{
    const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
    ENGINE_RETURN_IF_ERROR(UserData);
    return FPath::Combine(UserData.GetValue(), FString::Format("{}/{}Editor.toml", Folder, ProjectName));
}

TResult<void> FEditorUserFiles::Save(FStringView Folder, FStringView ProjectName, FStringView Text)
{
    const TResult<FString> File = GetFile(Folder, ProjectName);
    ENGINE_RETURN_IF_ERROR(File);
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FPath::GetDirectory(File.GetValue())));
    return FFileSystem::WriteTextFile(File.GetValue(), Text);
}

TResult<TOptional<FString>> FEditorUserFiles::Load(FStringView Folder, FStringView ProjectName)
{
    const TResult<FString> File = GetFile(Folder, ProjectName);
    ENGINE_RETURN_IF_ERROR(File);
    if (!FFileSystem::Exists(File.GetValue()))
    {
        return TOptional<FString>{};
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(File.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);
    return TOptional<FString>(Text.GetValue());
}
