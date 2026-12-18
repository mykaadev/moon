#include "ProjectBuild/Library/FProjectCode.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/Library/FSystem.h"
#include "Platform/Library/FPlatformShell.h"
#include "Platform/MProcess.h"
#include "Projects/Library/FProjects.h"

TResult<TUniquePtr<MProjectBuildTask>> FProjectCode::Start(FStringView EngineDirectory, FStringView ProjectFile)
{
    const TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(ProjectFile);
    ENGINE_RETURN_IF_ERROR(Project);
    const FString Directory = FPath::GetDirectory(FPath::MakeAbsolute(ProjectFile));
    const TArray<FString> Arguments = {FString("--files"), FString("--project"), Directory};
    return MProjectBuildTask::CreateTool(EngineDirectory, Arguments, FString::Format("Writing the solution of {}", Project->Name));
}

TResult<FString> FProjectCode::Open(FStringView ProjectFile)
{
    const TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(ProjectFile);
    ENGINE_RETURN_IF_ERROR(Project);
    const FString Directory = FPath::GetDirectory(FPath::MakeAbsolute(ProjectFile));
    const FString Solution = FPath::Combine(Directory, FString::Format("{}.sln", Project->Name));
    if (!FFileSystem::IsFile(Solution))
    {
        return MakeError("{}.sln was not written. The build output says why.", Project->Name);
    }

    // Rider or Visual Studio open the solution; VS Code opens the folder
    if (FPlatformShell::HasProgramFor("sln"))
    {
        ENGINE_RETURN_IF_ERROR(FPlatformShell::OpenFile(Solution));
        return FString::Format("Opened {}.sln.", Project->Name);
    }
    const FString VsCode = FindVsCode();
    if (VsCode.IsEmpty())
    {
        return MakeError("No program opens .sln files. Install Rider, Visual Studio or VS Code, then try again.");
    }
    FProcessDesc Desc;
    Desc.Arguments = {VsCode, Directory};
    Desc.WorkingDirectory = Directory;
    ENGINE_RETURN_IF_ERROR(MProcess::Launch(Desc));
    return FString::Format("Opened {} in VS Code.", Project->Name);
}

FString FProjectCode::FindVsCode()
{
    const FString Places[] = {
        FPath::Combine(FSystem::GetEnvironmentValue("LOCALAPPDATA"), "Programs/Microsoft VS Code/Code.exe"),
        FPath::Combine(FSystem::GetEnvironmentValue("ProgramFiles"), "Microsoft VS Code/Code.exe"),
    };
    for (const FString& Place : Places)
    {
        if (FFileSystem::IsFile(Place))
        {
            return Place;
        }
    }
    return FString();
}
