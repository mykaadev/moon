#include "Game/Project/Libraries/LGameProjectLocatorLibrary.h"

#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Types/FCommandLine.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"
#include "Projects/Libraries/LProjectsLibrary.h"

FString LGameProjectLocatorLibrary::FindProjectFile(const FCommandLine& CommandLine, FStringView ProjectName)
{
    if (const TOptional<FString> Option = CommandLine.GetValue("Project"))
    {
        return LPathLibrary::MakeAbsolute(Option.GetValue());
    }

    // A shared game has its project beside it; a build has it two folders above
    if (const FString Beside = LProjectsLibrary::FindProjectFile(LPlatformPathsLibrary::GetExecutableDirectory()); !Beside.IsEmpty())
    {
        return Beside;
    }
    const FString ProjectDirectory = LPathLibrary::Normalize(LPathLibrary::Combine(LPlatformPathsLibrary::GetExecutableDirectory(), "../.."));
    if (!ProjectName.IsEmpty())
    {
        return LPathLibrary::Combine(ProjectDirectory, FString::Format("{}.{}", ProjectName, FProjectDescriptor::FileExtension));
    }

    // A ready-made program has no project of its own: it takes the one it was put in
    return LProjectsLibrary::FindProjectFile(ProjectDirectory);
}
