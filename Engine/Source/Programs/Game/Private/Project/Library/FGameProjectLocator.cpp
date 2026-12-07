#include "Project/Library/FGameProjectLocator.h"

#include "FileSystem/Library/FPath.h"
#include "Misc/MCommandLine.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Projects/Data/FProjectDescriptor.h"

FString FGameProjectLocator::FindProjectFile(const MCommandLine& CommandLine, FStringView ProjectName)
{
    if (const TOptional<FString> Option = CommandLine.GetValue("Project"))
    {
        return FPath::MakeAbsolute(Option.GetValue());
    }
    const FString ProjectDirectory = FPath::Normalize(FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../.."));
    return FPath::Combine(ProjectDirectory, FString::Format("{}.{}", ProjectName, FProjectDescriptor::FileExtension));
}
