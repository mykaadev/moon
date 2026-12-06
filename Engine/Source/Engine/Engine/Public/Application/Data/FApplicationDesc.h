#pragma once

#include "CoreMinimal.h"
#include "Application/ApplicationTypes.h"
#include "Assets/FAssetId.h"
#include "Input/InputTypes.h"
#include "Misc/MCommandLine.h"
#include "Rendering/Data/FGoldenImage.h"

// The settings an application starts with
struct FApplicationDesc final
{
public: // Functions
    /**
     * Keeps the command line, so that the client can read its own options, and applies the
     * options that every application understands:
     *   -ExitAfterFrames=N   quit after N frames
     *   -Screenshot=File     with -ExitAfterFrames, save the last frame as a PNG image, once every asset has loaded
     *   -Scene=Id            start in the scene Id instead of the project's startup scene
     *   -Golden=File         run the golden-image test File, a .toml file, and fail unless the frame matches its picture
     *   -GoldenOutput=Folder with -Golden, where the captured picture and the difference go; the temporary folder by default
     *   -Benchmark[=Seconds] play the game's scripted run for that much game time, 30 seconds by default, measure it, and quit
     *   -BenchmarkReport=File with -Benchmark, write the report there
     *   -Offscreen           draw without showing a window, for machines without a display
     *   -NoCooked            read models from their sources, never from cooked data
     */
    TResult<void> ApplyCommandLine(const MCommandLine& InCommandLine);

public: // Variables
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

    /** True for a run that a machine starts, a smoke test or a benchmark: it reads none of the user's settings and saves nothing */
    [[nodiscard]] bool IsAutomated() const { return ExitAfterFrames.IsSet() || BenchmarkSeconds.IsSet(); }

    /** True when the last frame is saved: a screenshot or a golden-image test */
    [[nodiscard]] bool CapturesLastFrame() const { return !ScreenshotPath.IsEmpty() || Golden.IsSet(); }

    /** A mouse click that an automated run makes, at a frame and a window point */
    struct FScriptedClick final
    {
        /** The frame the button goes down; it comes up in the next */
        uint64 Frame = 0;

        /** Where, in window points */
        FVector2 Position{};

        /** True for the right button, false for the left */
        bool bRight = false;

        /** True to move the mouse there and press nothing, such as to show a tooltip or to carry a drag */
        bool bMoveOnly = false;

        /** True to press the left button there and hold it, for a drag; true in bRelease to let it go there */
        bool bPressOnly = false;
        bool bReleaseOnly = false;
    };

    /** With ExitAfterFrames, clicks to make, from -Click=frame:x,y[,right|move|down|up];... */
    TArray<FScriptedClick> ScriptedClicks;

    /** The folder with the assets of the project. Empty for an application without assets */
    FString ContentDirectory;

    /** The data file of the game's settings, which ReadGameSettings reads. Invalid when there is none */
    FAssetId GameSettings;

    /** Registers the game's components and subsystems before the application makes its first world. Null when the game has none */
    FRegisterComponentsFunction RegisterComponents = nullptr;

    /** The scene whose entities are in the world before the client's OnStart. Invalid when there is none */
    FAssetId StartupScene;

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
