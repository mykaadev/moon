#include "Editor/Common/Libraries/LEditorUserFilesLibrary.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"

TResult<FString> LEditorUserFilesLibrary::GetFile(FStringView Folder, FStringView ProjectName)
{
    const TResult<FString> UserData = LPlatformPathsLibrary::GetEngineUserDirectory();
    ENGINE_RETURN_IF_ERROR(UserData);
    return LPathLibrary::Combine(UserData.GetValue(), FString::Format("{}/{}Editor.ini", Folder, ProjectName));
}

TResult<void> LEditorUserFilesLibrary::Save(FStringView Folder, FStringView ProjectName, FStringView Text)
{
    const TResult<FString> File = GetFile(Folder, ProjectName);
    ENGINE_RETURN_IF_ERROR(File);
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(File.GetValue())));
    return LFileSystemLibrary::WriteTextFile(File.GetValue(), Text);
}

TResult<TOptional<FString>> LEditorUserFilesLibrary::Load(FStringView Folder, FStringView ProjectName)
{
    const TResult<FString> File = GetFile(Folder, ProjectName);
    ENGINE_RETURN_IF_ERROR(File);
    if (!LFileSystemLibrary::Exists(File.GetValue()))
    {
        return TOptional<FString>();
    }
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(File.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);
    return TOptional<FString>(Text.GetValue());
}
