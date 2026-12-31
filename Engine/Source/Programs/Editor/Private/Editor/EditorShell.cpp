#include "Editor/EditorShell.h"

#include "Application/Objects/MApplication.h"
#include "Core/Misc/Types/FCommandLine.h"
#include "Editor/Objects/MEditor.h"
#include "UI/Libraries/LUIFontFilesLibrary.h"

static constexpr FLogCategory LogEditorShell = FLogCategory("EditorShell");

int RunEditorShell(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction)
{
    const FCommandLine CommandLine = FCommandLine::FromMain(ArgumentCount, Arguments);
    TResult<FApplicationDesc> Desc = MakeProjectApplicationDesc(CommandLine, ProjectName);
    if (Desc.IsError())
    {
        LLogLibrary::Error(LogEditorShell, "{}", Desc.GetError().Message);
        return 1;
    }

    // The editor draws the world in its viewport, docks the developer panels, and keeps its layout
    const FString Name = Desc->Title;
    Desc->Title = FString::Format("{} Editor", Name);
    Desc->UserFileName = FString::Format("{}Editor", Name);
    Desc->WindowWidth = 1600;
    Desc->WindowHeight = 900;
    Desc->bWindowSettings = false;
    Desc->DeveloperTools = EDeveloperTools::Docked;
    Desc->DefaultLayout = "Level design";
    Desc->bDrawWorld = false;

    // It shows at once, as a cold start takes seconds
    FSplashDesc Splash;
    Splash.Title = Name;
    Splash.Detail = "in the editor";
    Splash.Kind = "OPENING PROJECT";
    Splash.Corner = FString::Format("{} \xC2\xB7 {}", ENGINE_VERSION_TEXT, ENGINE_BUILD_DEBUG != 0 ? "debug" : "development");
    Splash.Fonts = LUIFontFilesLibrary::GetAll();
    Desc->Splash = MoveTemp(Splash);

    // A command file runs at a fixed size and default layout, so pictures match everywhere
    if (CommandLine.GetValue("RunFile").IsSet())
    {
        Desc->bScripted = true;
        Desc->WindowWidth = 1920;
        Desc->WindowHeight = 1080;
    }

    // The editor opens the startup scene in its edit world; Play copies it into the play world
    Desc->bSetUpGame = false;

    const TResult<TUniquePtr<MApplication>> Application = MApplication::Create(Desc.GetValue());
    if (Application.IsError())
    {
        LLogLibrary::Error(LogEditorShell, "{}", Application.GetError().Message);
        return 1;
    }

    // Declared after the application, so that it is destroyed first
    MEditor Editor(Desc->ProjectFile, Name, CreateGameFunction);
    return Application.GetValue()->Run(Editor);
}
