#pragma once

#include "Application/ApplicationTypes.h"
#include "Application/Data/FApplicationDesc.h"
#include "Application/Data/FEngineSettings.h"
#include "Assets/FAssetId.h"
#include "Components/MComponentRegistry.h"
#include "Console/MConsole.h"
#include "CoreMinimal.h"
#include "Input/MInput.h"
#include "Misc/MCommandLine.h"
#include "Rendering/RenderingTypes.h"
#include "Settings/MSettings.h"
#include "UI/Data/FUIStyle.h"
#include "World/MWorld.h"

// Runs an application: opens the window, starts the engine's services and the project, and runs
// the frame loop for an MApplicationClient
//
//     TResult<TUniquePtr<MApplication>> Application = MApplication::Create(Desc);
//     return Application.GetValue()->Run(Client);
class MApplication final
{
public: // Functions
    /** Starts the platform layer and opens the window. Fails with a readable error, for example when there is no display */
    [[nodiscard]] static TResult<TUniquePtr<MApplication>> Create(const FApplicationDesc& Desc);

    /** Registers the components, behaviors and scene settings of every module linked into the program, beyond the world's own, with Types; a tool that makes worlds without an application starts here */
    static void RegisterModuleTypes(class MComponentRegistry& Types);

    /** Releases the world and its renderer, the modules, the audio, the UI, the assets, the renderer and the window, in that order */
    ~MApplication();

    MApplication(const MApplication&) = delete;
    MApplication& operator=(const MApplication&) = delete;

    /** Runs frames until RequestExit is called or the window closes. Returns the process exit code */
    int32 Run(class MApplicationClient& Client);

    /** Finishes the current frame, then leaves Run. A nonzero ExitCode reports a failure, and Run returns the first one */
    void RequestExit(int32 InExitCode = 0);

    /** Keyboard state for this frame */
    [[nodiscard]] MInput& GetInput() { return *Input; }

    /** Keyboard state for this frame */
    [[nodiscard]] const MInput& GetInput() const { return *Input; }

    /** The renderer that draws the frames */
    [[nodiscard]] class MRenderer& GetRenderer() { return *Renderer; }

    /** The index of every asset of the project, which also finds the content files that change while it runs */
    [[nodiscard]] class MAssetRegistry& GetAssetRegistry() { return *AssetRegistry; }

    /** Loads the textures and meshes of the project by id */
    [[nodiscard]] class MRenderAssets& GetRenderAssets() { return *RenderAssets; }

    /** The audio, which plays sounds; the setting audio.Volume is its master volume */
    [[nodiscard]] class MAudio& GetAudio() { return *Audio; }

    /** The worker threads for loading, decoding and physics; gameplay stays on the main thread */
    [[nodiscard]] class MJobSystem& GetJobs() { return *Jobs; }

    /** The UI layer: its style, fonts and notifications */
    [[nodiscard]] class MUIContext& GetUI() { return *UIContext; }

    /** The settings: the engine's, such as r.VSync, and those the game registers */
    [[nodiscard]] MSettings& GetSettings() { return Settings; }

    /** The settings: the engine's, such as r.VSync, and those the game registers */
    [[nodiscard]] const MSettings& GetSettings() const { return Settings; }

    /** The console: its commands, the engine's and the game's, and its output */
    [[nodiscard]] MConsole& GetConsole() { return Console; }

    /** The benchmark that measures this run, or null when the run is not a benchmark */
    [[nodiscard]] class MBenchmark* GetBenchmark() { return Benchmark.Get(); }

    /** The game's save slots */
    [[nodiscard]] class MSaveGames& GetSaveGames() { return *SaveGames; }

    /** The session: the subsystems that live across every world the application makes, such as when an editor's Play stops and starts */
    [[nodiscard]] MSession& GetSession() { return Session; }

    /** The game's world. The application steps it after the game's own callbacks, and draws its sprites */
    [[nodiscard]] MWorld& GetWorld() { return *GameWorld; }

    /** The component types and scene subsystems that tools can show, edit and save, and that the worlds make; a game registers its own before it starts */
    [[nodiscard]] MComponentRegistry& GetComponentTypes() { return ComponentTypes; }

    /** The project's prefabs: scenes read their instances through it, and a game places prefabs with Instantiate */
    [[nodiscard]] class MPrefabLibrary& GetPrefabs() { return *Prefabs; }

    /** The project's flipbooks, each read once and kept until its file changes */
    [[nodiscard]] class MFlipbookLibrary& GetFlipbooks() { return *Flipbooks; }

    /** Stops or resumes stepping the game's world, and holds its sounds while it stops; the client's own callbacks still run. An editor pauses a game this way */
    void SetWorldRunning(bool bRunning);

    /** True while the application steps the game's world */
    [[nodiscard]] bool IsWorldRunning() const { return bWorldRunning; }

    /** While the world is stopped, takes one fixed step of it at the next fixed step */
    void StepWorld() { bWorldStepPending = true; }

    /** True when the world takes a step in the fixed step that runs now: always while it runs, once after StepWorld while it is stopped */
    [[nodiscard]] bool IsWorldSteppingNow() const { return bWorldRunning || bWorldStepPending; }

    /** Replaces the game's world with an empty one; the old world's behaviors and world subsystems end now; the session's subsystems stay. An editor starts and ends play this way */
    void ResetWorld();

    /** Sets Name to Value in the user's settings and saves them, so the choice lasts between runs; a failure shows as a notice */
    void SetUserSetting(FStringView Name, FStringView Value);

    /** Adds the entities of the scene asset Scene to the world, after freeing the mesh data that nothing holds. Returns how many. The startup scene loads this way before the client's OnStart */
    TResult<int32> LoadScene(FAssetId Scene);

    /**
     * Reads the project's game settings, a SettingsType that the game registered with
     * RegisterStruct, from the data file the project names. It reads the file at each call, so a
     * play started in an editor sees the last save. Fails when the project names none, or the
     * file's table is not SettingsType's; a key the type does not have is a warning
     *
     *     const TResult<FShipGameSettings> Settings = Application.ReadGameSettings<FShipGameSettings>();
     */
    template <typename SettingsType>
    [[nodiscard]] TResult<SettingsType> ReadGameSettings() const
    {
        SettingsType Values{};
        if (const TResult<void> Read = ReadGameSettings(FReflection::GetStruct<SettingsType>(), &Values); Read.IsError())
        {
            return Read.GetError();
        }
        return Values;
    }

    /** Names the data file of the game's settings, for an editor whose project names another one */
    void SetGameSettings(FAssetId Id) { GameSettings = Id; }

    /** The command line that the application started with */
    [[nodiscard]] const MCommandLine& GetCommandLine() const { return Desc.CommandLine; }

    /** The name of the program, as in its window title */
    [[nodiscard]] const FString& GetTitle() const { return Desc.Title; }

    /** Loads the .input asset Id and adds its contexts and actions to the input */
    TResult<void> AddInputActions(FAssetId Id);

    /** Frames completed since Run started */
    [[nodiscard]] uint64 GetFrameCount() const { return FrameCount; }

    /** Seconds of real time since Run started, for what moves in tools, such as an animated thumbnail */
    [[nodiscard]] double GetRunSeconds() const;

    /** Frames per second, measured over the last half second; 0 until the first half second has passed */
    [[nodiscard]] float GetFrameRate() const { return FrameRate; }

    /** The most fixed steps the application takes in one frame, to catch up after a slow one */
    [[nodiscard]] int32 GetMaxFixedStepsPerFrame() const { return EngineSettings.MaxSteps.Get(); }

    /** Seconds that each fixed step advances */
    [[nodiscard]] float GetFixedDeltaTime() const { return 1.0f / EngineSettings.FixedStepRate.Get(); }

    /**
     * How far the current frame lies between the last fixed step and the next one, from 0
     * to 1. Positions blended with this value move smoothly when the frame rate and the
     * fixed step rate differ
     */
    [[nodiscard]] float GetFixedStepAlpha() const { return FixedStepAccumulator / GetFixedDeltaTime(); }

    /** Game time for each second of real time: the setting p.TimeScale */
    [[nodiscard]] float GetTimeScale() const { return EngineSettings.TimeScale.Get(); }

    /** Asks the game to start its player at Location, as an editor's Play from Here does; nothing for the game's own start */
    void SetPlayStart(TOptional<FVector> Location) { PlayStart = Location; }

    /** Where the game is asked to start its player; unset for the game's own start. A game that has a player reads it as it starts */
    [[nodiscard]] const TOptional<FVector>& GetPlayStart() const { return PlayStart; }

    /** The window the application draws into, for platform services such as native dialogs */
    [[nodiscard]] class MWindow& GetWindow() { return *Window; }

private:
    /** Constructor */
    explicit MApplication(const FApplicationDesc& InDesc);

    /** Reads the project's game settings into OutValues, an instance of Struct, as the template does */
    [[nodiscard]] TResult<void> ReadGameSettings(const struct FStructInfo& Struct, void* OutValues) const;

    /** Opens the window, starts the renderer and the worker threads */
    [[nodiscard]] TResult<void> StartPlatform();

    /** Opens the project: its assets, the audio, the saves, the modules, the prefabs and an empty world */
    [[nodiscard]] TResult<void> StartProject();

    /** Creates every module linked into the program, registers their types and starts them, in dependency order, with the services the application owns */
    void StartModules();

    /** Starts the UI layer, the developer tools and the panels the command line asks for */
    [[nodiscard]] TResult<void> StartUI();

    /** Starts the benchmark, loads the startup scene, starts the client and runs the -Exec commands */
    void StartRun(class MApplicationClient& Client);

    /** Runs one frame: the events, the fixed steps, the update, the drawing and the present. PreviousTime is when the last frame began, on the platform's clock */
    void RunFrame(class MApplicationClient& Client, uint64& PreviousTime);

    /** The real seconds since PreviousTime, which becomes now, or one fixed step while the run is locked to them; also counts the frame rate */
    [[nodiscard]] float AdvanceTime(uint64& PreviousTime);

    /** Runs the fixed steps that DeltaTime seconds add up to */
    void RunFixedSteps(class MApplicationClient& Client, float DeltaTime);

    /** Runs the once-per-frame update of the client, the world, the audio and the developer tools */
    void UpdateFrame(class MApplicationClient& Client, float DeltaTime, float GameDeltaTime);

    /** Reloads the assets whose files changed, draws the frame and the UI over it */
    void RenderFrame(class MApplicationClient& Client, float DeltaTime);

    /** Draws the game's world into the window's central area, then the client's drawing, its UI and the view tools over it */
    void DrawWorld(class MApplicationClient& Client);

    /** Adds the times of the frame's parts to the benchmark, and ends the run when it is done. Each is when that part began, on the platform's clock */
    void EndBenchmarkFrame(uint64 FrameStart, uint64 StepsStart, uint64 UpdateStart, uint64 RenderStart, uint64 PresentStart);

private: // Variables
    /** Longest frame that the client sees, in seconds. Longer pauses, such as a breakpoint, would otherwise arrive as one huge step */
    static constexpr float MaxDeltaTime = 0.25f;

    /** The settings the application started with */
    FApplicationDesc Desc;

    /** The engine's settings and the game's */
    MSettings Settings;

    /** The engine's own settings, such as r.VSync */
    FEngineSettings EngineSettings;

    /** The worker threads for loading, decoding and physics; it outlives the worlds */
    TUniquePtr<class MJobSystem> Jobs;

    /** Where the game is asked to start its player, or unset */
    TOptional<FVector> PlayStart;

    /** The view the game's camera culls by while culling is frozen, or unset */
    TOptional<FFrozenCulling> FrozenCulling;

    /** The console, which changes the settings */
    MConsole Console{Settings};

    /** The window */
    TUniquePtr<class MWindow> Window;

    /** The input devices and actions, a subsystem of the session */
    MInput* Input = nullptr;

    /** Draws the frames */
    TUniquePtr<class MRenderer> Renderer;

    /** The index of every asset of the project */
    TUniquePtr<class MAssetRegistry> AssetRegistry;

    /** Loads the textures and meshes of the project */
    TUniquePtr<class MRenderAssets> RenderAssets;

    /** Plays sounds */
    TUniquePtr<class MAudio> Audio;

    /** Measures the run for -Benchmark; null otherwise */
    TUniquePtr<class MBenchmark> Benchmark;

    /** The game's save slots */
    TUniquePtr<class MSaveGames> SaveGames;

    /** The session subsystems, which every world of the application runs */
    MSession Session;

    /** The project's prefabs */
    TUniquePtr<class MPrefabLibrary> Prefabs;

    /** The project's flipbooks */
    TUniquePtr<class MFlipbookLibrary> Flipbooks;

    /** The data file of the game's settings, or invalid when the project names none */
    FAssetId GameSettings;

    /** The UI layer. Lives inside the ImGui context lifetime */
    TUniquePtr<class MUIContext> UIContext;

    /** The game's world, the one world context of a game */
    TUniquePtr<MWorld> GameWorld;

    /** The component types that tools know */
    MComponentRegistry ComponentTypes;

    /** The modules linked into the program, in dependency order; they shut down in reverse */
    TArray<TUniquePtr<class MModule>> Modules;

    /** True while the loop steps the game's world */
    bool bWorldRunning = true;

    /** True when a stopped world takes one fixed step at the next fixed step */
    bool bWorldStepPending = false;

    /** Draws the game's world */
    TUniquePtr<class MWorldRenderer> WorldRenderer;

#if !ENGINE_BUILD_SHIPPING
    /** The developer tools, unless the description turns them off */
    TUniquePtr<class SDeveloperTools> DeveloperTools;
#endif

    /** True once RequestExit was called */
    bool bExitRequested = false;

    /** What Run returns: 0, or the first nonzero code given to RequestExit */
    int32 ExitCode = 0;

    /** Frames completed since Run started */
    uint64 FrameCount = 0;

    /** Ends an automated run at its last frame, and saves and compares that frame */
    TUniquePtr<class MFrameCapture> FrameCapture;

    /** The keys of the developer tools, which reach the input while the UI has the keyboard */
    TArray<EKey> ToolKeys;

    /** When Run started, in nanoseconds of the platform's clock */
    uint64 RunStartNanoseconds = 0;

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
