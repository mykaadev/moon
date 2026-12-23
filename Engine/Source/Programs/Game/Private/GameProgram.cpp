#include "GameProgram.h"

#include "Application/Library/FApplicationCommandLine.h"
#include "Application/MApplication.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/MCommandLine.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Project/Library/FGameProjectLocator.h"
#include "Projects/Library/FProjects.h"

static constexpr FLogCategory LogGameProgram = FLogCategory("GameProgram");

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
        return MakeError("{} Pass -Project=<path to {}.{}> when the executable is not in its project.", Project.GetError().Message, ProjectName, FProjectDescriptor::FileExtension);
    }

    FApplicationDesc Desc;
    Desc.Title = Project->GetTitle();
    Desc.ContentDirectory = FPath::Combine(FPath::GetDirectory(ProjectFile), "Content");
    Desc.ConfigDirectory = FPath::Combine(FPath::GetDirectory(ProjectFile), "Config");
    Desc.GameSettings = Project->GameSettings;
    Desc.StartupScene = Project->StartupScene;
    Desc.InputActions = Project->InputActions;
    Desc.bWindowSettings = true;
    if (const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory(Project->Name); UserData.IsOk())
    {
        Desc.SaveDirectory = FPath::Combine(UserData.GetValue(), "SaveGames");
#if ENGINE_BUILD_SHIPPING
        Desc.PlayerSettingsFile = FPath::Combine(UserData.GetValue(), "Settings.ini");
#endif
    }
    else
    {
        FLog::Warning(LogGameProgram, "{} Saved games and options last until the game closes.", UserData.GetError().Message);
    }
    ENGINE_RETURN_IF_ERROR(FApplicationCommandLine::Apply(Desc, CommandLine));
    return Desc;
}

int RunGameProgram(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction)
{
    const MCommandLine CommandLine = MCommandLine::FromMain(ArgumentCount, Arguments);
    TResult<FApplicationDesc> Desc = MakeProjectApplicationDesc(CommandLine, ProjectName);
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

    // Declared after the application, so that it is destroyed first
    const TUniquePtr<MGame> Game = CreateGameFunction();
    ENGINE_CHECKF(Game.IsValid(), "CreateGame() returned nothing for the project '{}'.", ProjectName);

    return Application.GetValue()->Run(*Game);
}
