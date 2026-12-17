#include "EditorShell.h"

#include "Application/MApplication.h"
#include "MEditor.h"
#include "Misc/MCommandLine.h"
#include "UI/Library/FUIFontFiles.h"

static constexpr FLogCategory LogEditorShell = FLogCategory("EditorShell");

int RunEditorShell(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction)
{
    const MCommandLine CommandLine = MCommandLine::Parse(ArgumentCount, Arguments);
    TResult<FApplicationDesc> Desc = MakeProjectApplicationDesc(CommandLine, ProjectName);
    if (Desc.IsError())
    {
        FLog::Error(LogEditorShell, "{}", Desc.GetError().Message);
        return 1;
    }

    // The editor draws the world in its viewport, keeps the developer panels docked beside its
    // own, and keeps a layout and settings apart from the game's
    const FString Name = Desc->Title;
    Desc->Title = FString::Format("{} Editor", Name);
    Desc->UserFileName = FString::Format("{}Editor", Name);
    Desc->WindowWidth = 1600;
    Desc->WindowHeight = 900;
    Desc->DeveloperTools = EDeveloperTools::Docked;
    Desc->DefaultLayout = "Level design";
    Desc->bDrawWorld = false;

    // It shows at once, as a cold start takes seconds
    FSplashDesc Splash;
    Splash.Title = Name;
    Splash.Detail = "in the editor";
    Splash.Kind = "OPENING PROJECT";
    Splash.Corner = FString::Format("{} \xC2\xB7 {}", ENGINE_VERSION_TEXT, ENGINE_BUILD_DEBUG != 0 ? "debug" : "development");
    Splash.Fonts = FUIFontFiles::GetAll();
    Desc->Splash = MoveTemp(Splash);

    // A command file runs at a fixed size with the default layout, so its pictures look the same on every machine
    if (CommandLine.GetValue("RunFile").IsSet())
    {
        Desc->bScripted = true;
        Desc->WindowWidth = 1920;
        Desc->WindowHeight = 1080;
    }

    // The editor opens the startup scene in its edit world; Play copies it into the play world, and adds the input actions
    Desc->bSetUpGame = false;

    const TResult<TUniquePtr<MApplication>> Application = MApplication::Create(Desc.GetValue());
    if (Application.IsError())
    {
        FLog::Error(LogEditorShell, "{}", Application.GetError().Message);
        return 1;
    }

    // Declared after the application, so that it is destroyed first
    MEditor Editor(Name, CreateGameFunction);
    return Application.GetValue()->Run(Editor);
}
