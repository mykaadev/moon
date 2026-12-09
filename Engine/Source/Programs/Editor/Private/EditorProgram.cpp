#include "EditorProgram.h"

#include "Application/MApplication.h"
#include "MEditor.h"
#include "Misc/MCommandLine.h"

static constexpr FLogCategory LogEditorProgram{"EditorProgram"};

int RunEditorProgram(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction)
{
    const MCommandLine CommandLine = MCommandLine::Parse(ArgumentCount, Arguments);
    TResult<FApplicationDesc> Desc = MakeProjectApplicationDesc(CommandLine, ProjectName);
    if (Desc.IsError())
    {
        FLog::Error(LogEditorProgram, "{}", Desc.GetError().Message);
        return 1;
    }

    // The editor draws the world in its viewport, keeps the developer panels docked beside its
    // own, and keeps a layout and settings apart from the game's
    Desc->Title = FString::Format("{} Editor", ProjectName);
    Desc->UserFileName = FString::Format("{}Editor", ProjectName);
    Desc->WindowWidth = 1600;
    Desc->WindowHeight = 900;
    Desc->DeveloperTools = EDeveloperTools::Docked;
    Desc->DefaultLayout = "Level design";
    Desc->bDrawWorld = false;

    // A command file runs at a fixed size with the default layout, so its pictures look the same on every machine
    if (CommandLine.GetValue("RunFile").IsSet())
    {
        Desc->bScripted = true;
        Desc->WindowWidth = 1920;
        Desc->WindowHeight = 1080;
    }

    // The editor opens the startup scene in its edit world; Play copies it into the play world
    const FAssetId StartupScene = Desc->StartupScene;
    Desc->StartupScene = FAssetId();

    const TResult<TUniquePtr<MApplication>> Application = MApplication::Create(Desc.GetValue());
    if (Application.IsError())
    {
        FLog::Error(LogEditorProgram, "{}", Application.GetError().Message);
        return 1;
    }

    // Declared after the application, so that it is destroyed first
    MEditor Editor(ProjectName, CreateGameFunction, StartupScene);
    return Application.GetValue()->Run(Editor);
}
