#include "Assistants/Library/FAssistantSetup.h"

#include "FileSystem/Library/FPath.h"
#include "Json/Library/FJsonWriter.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Projects/Library/FProjects.h"

FString FAssistantSetup::GetClaudeCodeLine(FStringView ContentDirectory)
{
    return FString::Format("claude mcp add moon -- \"{}\" -Mcp \"-Project={}\"", GetProgram(FPlatformPaths::GetExecutablePath()), GetProjectFile(ContentDirectory));
}

FString FAssistantSetup::GetJson(FStringView ContentDirectory)
{
    const FString Arguments =
        FJsonWriter::Array({FJsonWriter::String("-Mcp"), FJsonWriter::String(FString::Format("-Project={}", GetProjectFile(ContentDirectory)))});
    const FString Server = FJsonWriter::Object({FJsonField("command", FJsonWriter::String(GetProgram(FPlatformPaths::GetExecutablePath()))), FJsonField("args", Arguments)});
    const FString Servers = FJsonWriter::Object({FJsonField("moon", Server)});
    return FJsonWriter::Object({FJsonField("mcpServers", Servers)});
}

FString FAssistantSetup::GetProgram(FStringView EditorPath)
{
    // The two programs are named after the project: SandboxEditor and SandboxCLI
    const FString Name = FPath::GetBaseFileName(EditorPath);
    const FStringView Project = Name.EndsWith("Editor") ? Name.View().LeftChop(6) : Name.View();
    return FPath::Combine(FPath::GetDirectory(EditorPath), FPlatformPaths::GetExecutableFileName(FString::Format("{}CLI", Project)));
}

FString FAssistantSetup::GetProjectFile(FStringView ContentDirectory)
{
    return FPath::MakeAbsolute(FProjects::FindProjectFile(FPath::GetDirectory(ContentDirectory)));
}
