#pragma once

#include "Application/Types/ApplicationTypes.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Misc/Types/FCommandLine.h"
#include "Input/Types/InputTypes.h"
#include "Platform/Types/PlatformTypes.h"
#include "Rendering/Types/FGoldenImage.h"

// The settings an application starts with
struct FApplicationDesc final
{
    /** Window title */
    FString Title = "Application";

    /** Requested window width, in screen points */
    int32 WindowWidth = 1280;

    /** Requested window height, in screen points */
    int32 WindowHeight = 720;

    /** True when the window settings decide the size and the mode of the window, as in a game */
    bool bWindowSettings = false;

    /** The splash that shows until the first frame is there; unset for none. Automated runs show none */
    TOptional<FSplashDesc> Splash;

    /** The project file; empty for an application without a project */
    FString ProjectFile;

    /** The folder with the project's settings files; empty for an application without a project */
    FString ConfigDirectory;

    /** Quit after this many frames. Used by smoke tests and automation */
    TOptional<uint64> ExitAfterFrames;

    /** With ExitAfterFrames, the last frame is also saved to this PNG file */
    FString ScreenshotPath;

    /** Seconds of game time a benchmark measures, after its warm-up */
    TOptional<float> BenchmarkSeconds;

    /** Where a benchmark writes its report; empty writes it among the user's benchmarks */
    FString BenchmarkReportPath;

    /** True to draw without showing a window */
    bool bOffscreen = false;

    /** True to check every GPU call with the Vulkan validation layer, if installed */
    bool bValidation = ENGINE_BUILD_DEBUG != 0;

    /** True for a run driven by a command file, which reads and saves no user settings either */
    bool bScripted = false;

    /** True for a machine-started run: it reads none of the user's settings and saves nothing */
    [[nodiscard]] bool IsAutomated() const { return ExitAfterFrames.IsSet() || BenchmarkSeconds.IsSet() || bScripted; }

    /** True when the window follows the window settings: not without a window, and not in automated runs, whose pictures need their size */
    [[nodiscard]] bool FollowsWindowSettings() const { return bWindowSettings && !bOffscreen && !IsAutomated(); }

    /** True when the last frame is saved: a screenshot or a golden-image test */
    [[nodiscard]] bool CapturesLastFrame() const { return !ScreenshotPath.IsEmpty() || Golden.IsSet(); }

    /** With ExitAfterFrames, clicks to make, from -Click=frame:x,y[,right|move|down|up];... */
    TArray<FScriptedClick> ScriptedClicks;

    /** The folder with the assets of the project. Empty for an application without assets */
    FString ContentDirectory;

    /** The data file of the game's settings, which ReadGameSettings reads. Invalid when there is none */
    FAssetId GameSettings;

    /** The scene whose entities are in the world before the client's OnStart */
    FAssetId StartupScene;

    /** The startup scene by name or path, such as "Arena"; empty when there is none */
    FString StartupSceneName;

    /** The .input file whose actions are there before the client's OnStart. Invalid when there is none */
    FAssetId InputActions;

    /** False when the client opens the startup scene and adds input actions itself */
    bool bSetUpGame = true;

    /** The golden-image test this run makes, from -Golden; unset for none */
    TOptional<FGoldenImage> Golden;

    /** With Golden, where the captured picture and the difference are written */
    FString GoldenOutputDirectory;

    /** The command line that the application started with */
    FCommandLine CommandLine;

    /** How Debug and Development builds show the developer tools */
    EDeveloperTools DeveloperTools = EDeveloperTools::Overlay;

    /** The key that shows the developer overlay; empty for none */
    TOptional<EKey> DeveloperKey = EKey::F1;

    /** The layout the panels start with and that "Reset to" restores, such as "Default" */
    FString DefaultLayout = "Default";

    /** False when the client draws the world itself, as the editor's viewport does */
    bool bDrawWorld = true;

    /** The key that opens the command bar in Debug and Development builds, or empty for none */
    TOptional<EKey> CommandBarKey = EKey::Grave;

    /** The base name of the user's panel layout and settings files; the title when empty */
    FString UserFileName;

    /** The folder of the game's save slots; empty, or in automated runs, keeps them in memory */
    FString SaveDirectory;

    /** The file of the player's options in a released game; when empty, only builds that are not Shipping read a user file */
    FString PlayerSettingsFile;
};
