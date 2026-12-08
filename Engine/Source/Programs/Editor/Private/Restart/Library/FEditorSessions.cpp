#include "Restart/Library/FEditorSessions.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"

TResult<FString> FEditorSessions::GetFile(FStringView ProjectName)
{
    const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
    ENGINE_RETURN_IF_ERROR(UserData);
    return FPath::Combine(UserData.GetValue(), FString::Format("Sessions/{}Editor.toml", ProjectName));
}

TResult<void> FEditorSessions::Save(const FEditorSession& Session, FStringView ProjectName)
{
    const TResult<FString> File = GetFile(ProjectName);
    ENGINE_RETURN_IF_ERROR(File);
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FPath::GetDirectory(File.GetValue())));
    return FFileSystem::WriteTextFile(File.GetValue(), Write(Session));
}

TResult<FEditorSession> FEditorSessions::Load(FStringView ProjectName)
{
    const TResult<FString> File = GetFile(ProjectName);
    ENGINE_RETURN_IF_ERROR(File);
    const TResult<FString> Text = FFileSystem::ReadTextFile(File.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);
    (void)FFileSystem::DeleteFile(File.GetValue());
    return Read(Text.GetValue());
}

FString FEditorSessions::Write(const FEditorSession& Session)
{
    return FString::Format("[Session]\n{}", FPropertyText::Write(FReflection::GetStruct<FEditorSession>(), &Session, false, "Session"));
}

TResult<FEditorSession> FEditorSessions::Read(FStringView Text)
{
    FEditorSession Session;
    ENGINE_RETURN_IF_ERROR(FPropertyText::Read(FReflection::GetStruct<FEditorSession>(), &Session, Text, "Session"));
    return Session;
}
