#pragma once

#include "Application/ApplicationTypes.h"
#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "Misc/MCommandLine.h"
#include "Rendering/Data/FGoldenImage.h"

// The settings an application starts with
struct FApplicationDesc final
{
    /** Window title */
    FString Title = "Application";

    /** Requested window width, in screen points */
    int32 WindowWidth = 1280;

    /** Requested window height, in screen points */
    int32 WindowHeight = 720;

    /** True to wait for the display between frames. The default of the setting r.VSync */
    bool bVSync = true;

    /** Fixed simulation steps per second. The default of the setting p.FixedStepRate */
    float FixedUpdateRate = 60.0f;

    /** The most fixed steps in one frame; simulation time beyond this is dropped instead of piling up. The default of the setting p.MaxStepsPerFrame */
    int32 MaxFixedStepsPerFrame = 5;

    /** The folder with the project's settings files, Project.toml and Platforms/<Platform>.toml. Empty for an application without a project */
    FString ConfigDirectory;

    /** Quit after this many frames. Used by smoke tests and automation */
    TOptional<uint64> ExitAfterFrames;

    /** With ExitAfterFrames, the last frame is also saved to this PNG file */
    FString ScreenshotPath;

    /** Seconds of game time that a benchmark measures, after its warm-up; unset when the run is not a benchmark */
    TOptional<float> BenchmarkSeconds;

    /** Where a benchmark writes its report; empty writes it among the user's benchmarks */
    FString BenchmarkReportPath;

    /** True to draw without showing a window */
    bool bOffscreen = false;

    /** True to check every GPU call with the Vulkan validation layer, when it is installed. -Validation; always on in Debug builds */
    bool bValidation = ENGINE_BUILD_DEBUG != 0;

    /** True to read models from their cooked data when it is there. -NoCooked and golden-image tests turn it off, so the pixels never depend on what a machine has cooked */
    bool bReadCooked = true;

    /** True for a run driven by a command file, which reads and saves no user settings either */
    bool bScripted = false;

    /** True for a run that a machine starts, a smoke test, a benchmark or a command file: it reads none of the user's settings and saves nothing */
    [[nodiscard]] bool IsAutomated() const { return ExitAfterFrames.IsSet() || BenchmarkSeconds.IsSet() || bScripted; }

    /** True when the last frame is saved: a screenshot or a golden-image test */
    [[nodiscard]] bool CapturesLastFrame() const { return !ScreenshotPath.IsEmpty() || Golden.IsSet(); }

    /** With ExitAfterFrames, clicks to make, from -Click=frame:x,y[,right|move|down|up];... */
    TArray<FScriptedClick> ScriptedClicks;

    /** The folder with the assets of the project. Empty for an application without assets */
    FString ContentDirectory;

    /** The data file of the game's settings, which ReadGameSettings reads. Invalid when there is none */
    FAssetId GameSettings;

    /** The scene whose entities are in the world before the client's OnStart. Invalid when there is none */
    FAssetId StartupScene;

    /** The startup scene by name or path, such as "Arena" from -Scene=Arena, found once the assets are known. Empty
     *  when there is none */
    FString StartupSceneName;

    /** False when the client opens the startup scene itself, as the editor does in its edit world */
    bool bLoadStartupScene = true;

    /** The golden-image test this run makes, from -Golden; unset for none */
    TOptional<FGoldenImage> Golden;

    /** With Golden, where the captured picture and the difference are written */
    FString GoldenOutputDirectory;

    /** The command line that the application started with */
    MCommandLine CommandLine;

    /** How Debug and Development builds show the developer tools */
    EDeveloperTools DeveloperTools = EDeveloperTools::Overlay;

    /** The key that shows the developer overlay, or empty for none. -ShowPanels=Id,Id shows it at start with those panels open, and -Layout=Name with that layout */
    TOptional<EKey> DeveloperKey = EKey::F1;

    /** The layout that the panels start with, and that "Reset to" brings back: a preset such as "Default" or "Level design" */
    FString DefaultLayout = "Default";

    /** False when the client draws the world itself, as the editor's viewport does; the application then only clears the frame and calls the client's render callbacks */
    bool bDrawWorld = true;

    /** The key that opens the console in Debug and Development builds, or empty for none */
    TOptional<EKey> ConsoleKey = EKey::Grave;

    /** The base name of the user's files, the panel layout and the settings; the title when empty. Automated runs do not read or write them */
    FString UserFileName;

    /** The folder of the game's save slots; empty, or in automated runs, keeps them in memory */
    FString SaveDirectory;
};
