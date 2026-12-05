#include "Restart/Library/FEditorSessions.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"

TResult<FString> FEditorSessions::GetFile(FStringView ProjectName)
{
    const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
    if (UserData.IsError())
    {
        return UserData.GetError();
    }
    return FPath::Combine(UserData.GetValue(), FString::Format("Sessions/{}Editor.toml", ProjectName));
}

TResult<void> FEditorSessions::Save(const FEditorSession& Session, FStringView ProjectName)
{
    const TResult<FString> File = GetFile(ProjectName);
    if (File.IsError())
    {
        return File.GetError();
    }
    if (const TResult<void> Made = FFileSystem::CreateDirectories(FPath::GetDirectory(File.GetValue())); Made.IsError())
    {
        return Made.GetError();
    }
    return FFileSystem::WriteTextFile(File.GetValue(), Write(Session));
}

TResult<FEditorSession> FEditorSessions::Load(FStringView ProjectName)
{
    const TResult<FString> File = GetFile(ProjectName);
    if (File.IsError())
    {
        return File.GetError();
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(File.GetValue());
    if (Text.IsError())
    {
        return Text.GetError();
    }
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
    if (const TResult<void> Parsed = FPropertyText::Read(FReflection::GetStruct<FEditorSession>(), &Session, Text, "Session"); Parsed.IsError())
    {
        return Parsed.GetError();
    }
    return Session;
}
