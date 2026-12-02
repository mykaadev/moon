#include "GameProgram.h"

#include "Application/MApplication.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/MCommandLine.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Projects/Library/FProjects.h"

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
    [[nodiscard]] static FString FindProjectFile(const MCommandLine& CommandLine, FStringView ProjectName)
    {
        if (const TOptional<FString> Option = CommandLine.GetValue("Project"))
        {
            return FPath::MakeAbsolute(Option.GetValue());
        }
        const FString ProjectDirectory = FPath::Normalize(FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../.."));
        return FPath::Combine(ProjectDirectory, FString::Format("{}.project", ProjectName));
    }
};

TResult<FApplicationDesc> MakeProjectApplicationDesc(const MCommandLine& CommandLine, FStringView ProjectName)
{
    if (CommandLine.HasFlag("Verbose"))
    {
        FLog::SetMinimumLevel(ELogLevel::Verbose);
    }

    const FString ProjectFile = FGameProjectLocator::FindProjectFile(CommandLine, ProjectName);
    const TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(ProjectFile);
    if (Project.IsError())
    {
        return MakeError("{} Pass -Project=<path to {}.project> when the executable is not in its project.", Project.GetError().Message, ProjectName);
    }

    FApplicationDesc Desc;
    Desc.Title = FString(ProjectName);
    Desc.ContentDirectory = FPath::Combine(FPath::GetDirectory(ProjectFile), "Content");
    Desc.ConfigDirectory = FPath::Combine(FPath::GetDirectory(ProjectFile), "Config");
    Desc.StartupData = Project->StartupData;
    Desc.StartupScene = Project->StartupScene;
    if (const TResult<void> Applied = Desc.ApplyCommandLine(CommandLine); Applied.IsError())
    {
        return Applied.GetError();
    }
    return Desc;
}

int RunGameProgram(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction, FRegisterComponentsFunction RegisterComponentsFunction)
{
    const MCommandLine CommandLine = MCommandLine::Parse(ArgumentCount, Arguments);
    const TResult<FApplicationDesc> Desc = MakeProjectApplicationDesc(CommandLine, ProjectName);
    if (Desc.IsError())
    {
        FLog::Error(LogGameProgram, "{}", Desc.GetError().Message);
        return 1;
    }

    const TResult<TUniquePtr<MApplication>> Application = MApplication::Create(Desc.GetValue());
    if (Application.IsError())
    {
        FLog::Error(LogGameProgram, "{}", Application.GetError().Message);
        return 1;
    }

    // The game's components are known before the startup scene loads
    RegisterComponentsFunction(Application.GetValue()->GetComponentTypes());

    // Declared after the application, so that it is destroyed first
    const TUniquePtr<MGame> Game = CreateGameFunction();
    ENGINE_CHECKF(Game.IsValid(), "CreateGame() returned nothing for the project '{}'.", ProjectName);

    return Application.GetValue()->Run(*Game);
}
