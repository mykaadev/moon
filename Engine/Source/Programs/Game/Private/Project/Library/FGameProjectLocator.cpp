#include "Project/Library/FGameProjectLocator.h"

#include "FileSystem/Library/FPath.h"
#include "Misc/MCommandLine.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Projects/Library/FProjects.h"

FString FGameProjectLocator::FindProjectFile(const MCommandLine& CommandLine, FStringView ProjectName)
{
    if (const TOptional<FString> Option = CommandLine.GetValue("Project"))
    {
        return FPath::MakeAbsolute(Option.GetValue());
    }

    // A game that was made to share has its project beside it; a build has it two folders above, as it is in Binaries
    if (const FString Beside = FProjects::FindProjectFile(FPlatformPaths::GetExecutableDirectory()); !Beside.IsEmpty())
    {
        return Beside;
    }
    const FString ProjectDirectory = FPath::Normalize(FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../.."));
    if (!ProjectName.IsEmpty())
    {
        return FPath::Combine(ProjectDirectory, FString::Format("{}.{}", ProjectName, FProjectDescriptor::FileExtension));
    }

    // A ready-made program has no project of its own: it takes the one it was put in
    return FProjects::FindProjectFile(ProjectDirectory);
}
