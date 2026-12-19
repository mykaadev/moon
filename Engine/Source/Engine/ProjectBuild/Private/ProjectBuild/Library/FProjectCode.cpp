#include "ProjectBuild/Library/FProjectCode.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Platform/Library/FCodeEditor.h"
#include "Projects/Library/FProjects.h"

TResult<TUniquePtr<MProjectBuildTask>> FProjectCode::Start(FStringView EngineDirectory, FStringView ProjectFile)
{
    const TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(ProjectFile);
    ENGINE_RETURN_IF_ERROR(Project);
    const FString Directory = FPath::GetDirectory(FPath::MakeAbsolute(ProjectFile));
    const TArray<FString> Arguments = {FString("--files"), FString("--project"), Directory};
    return MProjectBuildTask::CreateTool(EngineDirectory, Arguments, FString::Format("Writing the solution of {}", Project->Name));
}

TResult<FString> FProjectCode::Open(const MSettings& Settings, FStringView ProjectFile)
{
    const TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(ProjectFile);
    ENGINE_RETURN_IF_ERROR(Project);
    const FString Directory = FPath::GetDirectory(FPath::MakeAbsolute(ProjectFile));
    const FString Solution = FPath::Combine(Directory, FString::Format("{}.sln", Project->Name));
    if (!FFileSystem::IsFile(Solution))
    {
        return MakeError("{}.sln was not written. The build output says why.", Project->Name);
    }
    return FCodeEditor::OpenSolution(Settings, Solution);
}
