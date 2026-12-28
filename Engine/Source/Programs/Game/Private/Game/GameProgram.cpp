#include "Game/GameProgram.h"

#include "Application/Libraries/LApplicationCommandLineLibrary.h"
#include "Application/Objects/MApplication.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Types/FCommandLine.h"
#include "Game/Project/Libraries/LGameProjectLocatorLibrary.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"
#include "Projects/Libraries/LProjectsLibrary.h"
#include "World/Chunks/Libraries/LChunksLibrary.h"

static constexpr FLogCategory LogGameProgram = FLogCategory("GameProgram");

TResult<FApplicationDesc> MakeProjectApplicationDesc(const FCommandLine& CommandLine, FStringView ProjectName)
{
    if (CommandLine.HasFlag("Verbose"))
    {
        LLogLibrary::SetMinimumLevel(ELogLevel::Verbose);
    }

    const FString ProjectFile = LGameProjectLocatorLibrary::FindProjectFile(CommandLine, ProjectName);
    ENGINE_RETURN_IF_ERROR(LChunksLibrary::MountAll(LPathLibrary::GetDirectory(ProjectFile)));
    const TResult<FProjectDescriptor> Project = LProjectsLibrary::LoadDescriptor(ProjectFile);
    if (Project.IsError())
    {
        return MakeError("{} Pass -Project=<path to {}.{}> when the executable is not in its project.", Project.GetError().Message, ProjectName, FProjectDescriptor::FileExtension);
    }

    FApplicationDesc Desc;
    Desc.Title = Project->GetTitle();
    Desc.ProjectFile = ProjectFile;
    Desc.ContentDirectory = LPathLibrary::Combine(LPathLibrary::GetDirectory(ProjectFile), "Content");
    Desc.ConfigDirectory = LPathLibrary::Combine(LPathLibrary::GetDirectory(ProjectFile), "Config");
    Desc.GameSettings = Project->GameSettings;
    Desc.StartupScene = Project->StartupScene;
    Desc.InputActions = Project->InputActions;
    Desc.bWindowSettings = true;
    if (const TResult<FString> UserData = LPlatformPathsLibrary::GetUserDataDirectory(Project->Name); UserData.IsOk())
    {
        Desc.SaveDirectory = LPathLibrary::Combine(UserData.GetValue(), "SaveGames");
#if ENGINE_BUILD_SHIPPING
        Desc.PlayerSettingsFile = LPathLibrary::Combine(UserData.GetValue(), "Settings.ini");
#endif
    }
    else
    {
        LLogLibrary::Warning(LogGameProgram, "{} Saved games and options last until the game closes.", UserData.GetError().Message);
    }
    ENGINE_RETURN_IF_ERROR(LApplicationCommandLineLibrary::Apply(Desc, CommandLine));
    return Desc;
}

int RunGameProgram(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction)
{
    const FCommandLine CommandLine = FCommandLine::FromMain(ArgumentCount, Arguments);
    TResult<FApplicationDesc> Desc = MakeProjectApplicationDesc(CommandLine, ProjectName);
    if (Desc.IsError())
    {
        LLogLibrary::Error(LogGameProgram, "{}", Desc.GetError().Message);
        return 1;
    }

    const TResult<TUniquePtr<MApplication>> Application = MApplication::Create(Desc.GetValue());
    if (Application.IsError())
    {
        LLogLibrary::Error(LogGameProgram, "{}", Application.GetError().Message);
        return 1;
    }

    // Declared after the application, so that it is destroyed first
    const TUniquePtr<MGame> Game = CreateGameFunction();
    ENGINE_CHECKF(Game.IsValid(), "CreateGame() returned nothing for the project '{}'.", ProjectName);

    return Application.GetValue()->Run(*Game);
}
