#include "ProjectBuild/Libraries/LProjectCodeLibrary.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Platform/Libraries/LCodeEditorLibrary.h"
#include "Projects/Libraries/LProjectsLibrary.h"

TResult<TUniquePtr<MProjectBuildTask>> LProjectCodeLibrary::Start(FStringView EngineDirectory, FStringView ProjectFile)
{
    const TResult<FProjectDescriptor> Project = LProjectsLibrary::LoadDescriptor(ProjectFile);
    ENGINE_RETURN_IF_ERROR(Project);
    const FString Directory = LPathLibrary::GetDirectory(LPathLibrary::MakeAbsolute(ProjectFile));
    const TArray<FString> Arguments = {FString("--files"), FString("--project"), Directory};
    return MProjectBuildTask::CreateTool(EngineDirectory, Arguments, FString::Format("Writing the solution of {}", Project->Name));
}

TResult<FString> LProjectCodeLibrary::Open(const MSettingRegistry& Settings, FStringView ProjectFile)
{
    const TResult<FProjectDescriptor> Project = LProjectsLibrary::LoadDescriptor(ProjectFile);
    ENGINE_RETURN_IF_ERROR(Project);
    const FString Directory = LPathLibrary::GetDirectory(LPathLibrary::MakeAbsolute(ProjectFile));
    const FString Solution = LPathLibrary::Combine(Directory, FString::Format("{}.sln", Project->Name));
    if (!LFileSystemLibrary::IsFile(Solution))
    {
        return MakeError("{}.sln was not written. The build output says why.", Project->Name);
    }
    return LCodeEditorLibrary::OpenSolution(Settings, Solution);
}
