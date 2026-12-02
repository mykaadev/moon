#include "Project/Library/FGameProjectLocator.h"

FString FGameProjectLocator::FindProjectFile(const MCommandLine& CommandLine, FStringView ProjectName)
{
    if (const TOptional<FString> Option = CommandLine.GetValue("Project"))
    {
        return FPath::MakeAbsolute(Option.GetValue());
    }
    const FString ProjectDirectory = FPath::Normalize(FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../.."));
    return FPath::Combine(ProjectDirectory, FString::Format("{}.project", ProjectName));
}
