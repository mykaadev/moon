#include "GameProgram.h"

#include "Application/Application.h"
#include "FileSystem/Path.h"
#include "Misc/CommandLine.h"
#include "Platform/PlatformPaths.h"
#include "ProjectDescriptor.h"

static constexpr FLogCategory LogGameProgram{"GameProgram"};

// Finds the project file that a game executable belongs to
class FGameProjectLocator final
{
public: // Functions
    FGameProjectLocator() = delete;

    /**
     * The -Project option when it is given. Otherwise <ProjectName>.project two folders
     * above the executable, because builds put it in <Project>/Binaries/<Configuration>
     */
    [[nodiscard]] static FString FindProjectFile(const FCommandLine& CommandLine, FStringView ProjectName)
    {
        if (const TOptional<FString> Option = CommandLine.GetValue("Project"))
        {
            return FPath::MakeAbsolute(Option.GetValue());
        }
        const FString ProjectDirectory = FPath::Normalize(FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../.."));
        return FPath::Combine(ProjectDirectory, FString::Format("{}.project", ProjectName));
    }
};

int RunGameProgram(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction)
{
    const FCommandLine CommandLine = FCommandLine::Parse(ArgumentCount, Arguments);
    if (CommandLine.HasFlag("Verbose"))
    {
        FLog::SetMinimumLevel(ELogLevel::Verbose);
    }

    const FString ProjectFile = FGameProjectLocator::FindProjectFile(CommandLine, ProjectName);
    const TResult<FProjectDescriptor> Project = FProjectDescriptor::Load(ProjectFile);
    if (Project.IsError())
    {
        FLog::Error(LogGameProgram, "{} Pass -Project=<path to {}.project> when the executable is not in its project.", Project.GetError().Message, ProjectName);
        return 1;
    }

    FApplicationDesc Desc;
    Desc.Title = FString(ProjectName);
    Desc.ContentDirectory = FPath::Combine(FPath::GetDirectory(ProjectFile), "Content");
    Desc.ConfigDirectory = FPath::Combine(FPath::GetDirectory(ProjectFile), "Config");
    Desc.StartupData = Project->StartupData;
    if (const TResult<void> Applied = Desc.ApplyCommandLine(CommandLine); Applied.IsError())
    {
        FLog::Error(LogGameProgram, "{}", Applied.GetError().Message);
        return 1;
    }

    const TResult<TUniquePtr<MApplication>> Application = MApplication::Create(Desc);
    if (Application.IsError())
    {
        FLog::Error(LogGameProgram, "{}", Application.GetError().Message);
        return 1;
    }

    // Declared after the application, so that it is destroyed first
    const TUniquePtr<MGame> Game = CreateGameFunction();
    ENGINE_CHECKF(Game.IsValid(), "CreateGame() returned nothing for the project '{}'.", ProjectName);

    return Application.GetValue()->Run(*Game);
}
