#pragma once

#include "AssetId.h"
#include "CoreMinimal.h"
#include "DataAsset.h"
#include "Input/Input.h"
#include "Misc/CommandLine.h"
#include "Console/Console.h"
#include "Settings/Settings.h"
#include "World/World.h"
#include "UI/UIStyle.h"

// The settings an application starts with
struct FApplicationDesc final
{
public: // Functions
    /**
     * Keeps the command line, so that the client can read its own options, and applies the
     * options that every application understands:
     *   -ExitAfterFrames=N   quit after N frames
     *   -Screenshot=File     with -ExitAfterFrames, save the last frame as a PNG image
     */
    TResult<void> ApplyCommandLine(const FCommandLine& InCommandLine);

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

    /** The folder with the assets of the project. Empty for an application without assets */
    FString ContentDirectory;

    /** The data asset that is read at startup. Invalid when there is none */
    FAssetId StartupData;

    /** The command line that the application started with */
    FCommandLine CommandLine;

    /** The key that shows the developer overlay (a menu bar and panels) in Debug and Development builds, or empty for none. -ShowPanels=Id,Id shows it at start with those panels open, and -Layout=Name with that layout */
    TOptional<EKey> DeveloperKey = EKey::F1;

    /** The key that opens the console in Debug and Development builds, or empty for none */
    TOptional<EKey> ConsoleKey = EKey::Grave;

    /** The base name of the user's files, the panel layout and the settings; the title when empty. Automated runs do not read or write them */
    FString UserFileName;
};

// Runs an application: owns the platform layer, the window, input, the renderer, the
// assets, the ImGui context and the UI layer, and runs the frame loop for an MApplicationClient
//
// Owner of:   the window, the input state, the renderer, the asset manager, the startup data, the settings, the console, the game's world and its renderer, the ImGui context, the UI context, frame timing
// Writes:     RequestExit
// Reads:      GetInput, GetRenderer, GetAssets, GetUI, GetSettings, GetConsole, GetWorld, GetStartupData, GetCommandLine, GetTitle, GetFrameCount, GetFrameRate, GetFixedDeltaTime, GetFixedStepAlpha
// Events:     the client callbacks, in frame order
// Uses:       Core, the platform layer
// Saved:      nothing
class MApplication final
{
public: // Functions
    /** Starts the platform layer and opens the window. Fails with a readable error, for example when there is no display */
    [[nodiscard]] static TResult<TUniquePtr<MApplication>> Create(const FApplicationDesc& Desc);

    /** Releases the world and its renderer, ImGui, the assets, the renderer, the window and the platform layer, in that order */
    ~MApplication();

    MApplication(const MApplication&) = delete;
    MApplication& operator=(const MApplication&) = delete;

    /** Runs frames until RequestExit is called or the window closes. Returns the process exit code */
    int32 Run(class MApplicationClient& Client);

    /** Finishes the current frame, then leaves Run. A nonzero ExitCode reports a failure, and Run returns the first one */
    void RequestExit(int32 InExitCode = 0);

    /** Keyboard state for this frame */
    [[nodiscard]] MInput& GetInput() { return Input; }

    /** Keyboard state for this frame */
    [[nodiscard]] const MInput& GetInput() const { return Input; }

    /** The renderer that draws the frames */
    [[nodiscard]] class MRenderer& GetRenderer() { return *Renderer; }

    /** Loads the assets of the project by id */
    [[nodiscard]] class MAssetManager& GetAssets() { return *Assets; }

    /** The UI layer: its style, fonts and notifications */
    [[nodiscard]] class SUIContext& GetUI() { return *UIContext; }

    /** The settings: the engine's, such as r.VSync, and those the game registers */
    [[nodiscard]] MSettings& GetSettings() { return Settings; }

    /** The settings: the engine's, such as r.VSync, and those the game registers */
    [[nodiscard]] const MSettings& GetSettings() const { return Settings; }

    /** The console: its commands, the engine's and the game's, and its output */
    [[nodiscard]] MConsole& GetConsole() { return Console; }

    /** The game's world. The application steps it after the game's own callbacks, and draws its sprites */
    [[nodiscard]] MWorld& GetWorld() { return *GameWorld; }

    /** The values of the startup data asset of the project, or null when the project has none */
    [[nodiscard]] const FDataAsset* GetStartupData() const { return StartupData.IsSet() ? &StartupData.GetValue() : nullptr; }

    /** The command line that the application started with */
    [[nodiscard]] const FCommandLine& GetCommandLine() const { return Desc.CommandLine; }

    /** The name of the program, as in its window title */
    [[nodiscard]] const FString& GetTitle() const { return Desc.Title; }

    /** Loads the .input asset Id and adds its contexts and actions to the input */
    TResult<void> AddInputActions(FAssetId Id);

    /** Frames completed since Run started */
    [[nodiscard]] uint64 GetFrameCount() const { return FrameCount; }

    /** Frames per second, measured over the last half second; 0 until the first half second has passed */
    [[nodiscard]] float GetFrameRate() const { return FrameRate; }

    /** Seconds that each fixed step advances */
    [[nodiscard]] float GetFixedDeltaTime() const { return 1.0f / FixedStepRateSetting.Get(); }

    /**
     * How far the current frame lies between the last fixed step and the next one, from 0
     * to 1. Positions blended with this value move smoothly when the frame rate and the
     * fixed step rate differ
     */
    [[nodiscard]] float GetFixedStepAlpha() const { return FixedStepAccumulator / GetFixedDeltaTime(); }

    /** The platform window, for platform services such as native dialogs */
    [[nodiscard]] struct SDL_Window* GetPlatformWindow() const { return Window; }

private:
    /** Constructor */
    explicit MApplication(const FApplicationDesc& InDesc);

    /** Registers the engine's settings and console commands, and reads the settings files and the command line */
    TResult<void> InitializeSettings();

    /** Sets the log's minimum level to the setting log.Level */
    void ApplyLogLevel();

    /** The UI style that the settings ui.Density and ui.Scale ask for */
    [[nodiscard]] FUIStyle GetSettingsStyle() const;

    /** Sends platform events to ImGui and to the input state */
    void PollEvents();

    /** True for the key with the platform Scancode when it is the developer key or the console key */
    [[nodiscard]] bool IsToolKey(uint32 Scancode) const;

    /** Runs the fixed steps that DeltaTime seconds add up to */
    void RunFixedSteps(class MApplicationClient& Client, float DeltaTime);

    /** Creates the ImGui context, the UI layer, and the ImGui platform and renderer backends */
    TResult<void> InitializeImGui();

    /** Destroys the UI layer, the ImGui backends and the ImGui context */
    void ShutdownImGui();

    /** Starts the ImGui frame, before the client builds its windows */
    void BeginImGuiFrame();

    /** Draws the UI overlays, then the ImGui windows on top of the frame */
    void RenderImGui();

private: // Variables
    /** Longest frame that the client sees, in seconds. Longer pauses, such as a breakpoint, would otherwise arrive as one huge step */
    static constexpr float MaxDeltaTime = 0.25f;

    /** The settings the application started with */
    FApplicationDesc Desc;

    /** The engine's settings and the game's */
    MSettings Settings;

    /** r.VSync: wait for the display between frames */
    TSetting<bool> VSyncSetting;

    /** p.FixedStepRate: fixed steps per second, read at start */
    TSetting<float> FixedStepRateSetting;

    /** p.MaxStepsPerFrame: the most fixed steps in one frame */
    TSetting<int32> MaxStepsSetting;

    /** log.Level: the least important log messages that are written */
    TSetting<FString> LogLevelSetting;

    /** ui.Density: compact or comfortable rows */
    TSetting<FString> UIDensitySetting;

    /** ui.Scale: the user's UI scale, on top of the display scale */
    TSetting<float> UIScaleSetting;

    /** p.TimeScale: game time for each second of real time, a cheat */
    TSetting<float> TimeScaleSetting;

    /** The console, which changes the settings */
    MConsole Console{Settings};

    /** True once the platform layer is started */
    bool bPlatformInitialized = false;

    /** True once the ImGui context exists */
    bool bImGuiInitialized = false;

    /** The window. The application owns and destroys it */
    struct SDL_Window* Window = nullptr;

    /** Keyboard state */
    MInput Input;

    /** Draws the frames */
    TUniquePtr<class MRenderer> Renderer;

    /** Loads the assets of the project */
    TUniquePtr<class MAssetManager> Assets;

    /** The values of the startup data asset, when the project has one */
    TOptional<FDataAsset> StartupData;

    /** The UI layer. Lives inside the ImGui context lifetime */
    TUniquePtr<class SUIContext> UIContext;

    /** The game's world, the one world context of a game */
    TUniquePtr<MWorld> GameWorld;

    /** Draws the game's world */
    TUniquePtr<class MWorldRenderer> WorldRenderer;

#if !ENGINE_BUILD_SHIPPING
    /** The developer overlay, when the application has a developer key */
    TUniquePtr<class SDeveloperTools> DeveloperTools;
#endif

    /** True once RequestExit was called */
    bool bExitRequested = false;

    /** What Run returns: 0, or the first nonzero code given to RequestExit */
    int32 ExitCode = 0;

    /** Frames completed since Run started */
    uint64 FrameCount = 0;

    /** Seconds over which the frame rate is measured */
    static constexpr float FrameRateWindow = 0.5f;

    /** Frames per second, measured over the last window */
    float FrameRate = 0.0f;

    /** Frames counted in the current frame-rate window */
    int32 FrameRateFrames = 0;

    /** Seconds counted in the current frame-rate window */
    float FrameRateTime = 0.0f;

    /** Simulation time not yet covered by a fixed step, in seconds */
    float FixedStepAccumulator = 0.0f;
};
