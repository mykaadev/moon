#include "McpEditor/Assistants/Libraries/LAssistantSetupLibrary.h"

#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Json/Libraries/LJsonWriterLibrary.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"
#include "Projects/Libraries/LProjectsLibrary.h"

FString LAssistantSetupLibrary::GetClaudeCodeLine(FStringView ContentDirectory)
{
    return FString::Format("claude mcp add moon -- \"{}\" -Mcp \"-Project={}\"", GetProgram(LPlatformPathsLibrary::GetExecutablePath()), GetProjectFile(ContentDirectory));
}

FString LAssistantSetupLibrary::GetJson(FStringView ContentDirectory)
{
    const FString Arguments =
        LJsonWriterLibrary::Array({LJsonWriterLibrary::String("-Mcp"), LJsonWriterLibrary::String(FString::Format("-Project={}", GetProjectFile(ContentDirectory)))});
    const FString Server = LJsonWriterLibrary::Object({FJsonField("command", LJsonWriterLibrary::String(GetProgram(LPlatformPathsLibrary::GetExecutablePath()))), FJsonField("args", Arguments)});
    const FString Servers = LJsonWriterLibrary::Object({FJsonField("moon", Server)});
    return LJsonWriterLibrary::Object({FJsonField("mcpServers", Servers)});
}

FString LAssistantSetupLibrary::GetProgram(FStringView EditorPath)
{
    // The two programs are named after the project: SandboxEditor and SandboxCLI
    const FString Name = LPathLibrary::GetBaseFileName(EditorPath);
    const FStringView Project = Name.EndsWith("Editor") ? Name.View().LeftChop(6) : Name.View();
    return LPathLibrary::Combine(LPathLibrary::GetDirectory(EditorPath), LPlatformPathsLibrary::GetExecutableFileName(FString::Format("{}CLI", Project)));
}

FString LAssistantSetupLibrary::GetProjectFile(FStringView ContentDirectory)
{
    return LPathLibrary::MakeAbsolute(LProjectsLibrary::FindProjectFile(LPathLibrary::GetDirectory(ContentDirectory)));
}
