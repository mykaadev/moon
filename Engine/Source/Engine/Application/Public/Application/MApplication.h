#pragma once

#include "Application/ApplicationTypes.h"
#include "Application/Data/FApplicationDesc.h"
#include "Application/Data/FTimeSettings.h"
#include "Application/MFrameClock.h"
#include "Application/MLoadWait.h"
#include "Assets/FAssetId.h"
#include "Benchmark/MBenchmark.h"
#include "Components/MComponentRegistry.h"
#include "Console/MConsole.h"
#include "CoreMinimal.h"
#include "Misc/MCommandLine.h"
#include "Modules/MRegistries.h"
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

    /** Releases the world and its renderer, the modules, the audio, the UI, the assets, the renderer and the window, in that order */
    ~MApplication();

    MApplication(const MApplication&) = delete;
    MApplication& operator=(const MApplication&) = delete;

    /** Says on the splash what the start does now, such as "Loading the scene Arena", and how much of it is done, from 0 to 1. Without a splash it does nothing */
    void ShowStartStep(FStringView Text, float Progress);

    /** Runs frames until RequestExit is called or the window closes. Returns the process exit code */
    int32 Run(class MApplicationClient& Client);

    /** Finishes the current frame, then leaves Run. A nonzero ExitCode reports a failure, and Run returns the first one */
    void RequestExit(int32 InExitCode = 0);

    /** Saves this frame to the PNG file Path once it is drawn, its UI included: the whole window, or only the panel
     *  PanelId, brought to the front first. OnSaved, when set, hears whether it was saved and, when Reference names a stored picture,
     *  whether it looks like that one */
    void SavePicture(
        FStringView Path, FStringView PanelId = {}, FStringView Reference = {}, TFunction<void(TResult<void>)> OnSaved = {});

    /** Drops the pictures asked for and not saved yet, without telling their OnSaved, as when what asked goes away */
    void CancelPictures();

    /**
     * True while something the picture will show still loads: the renderer's textures and meshes,
     * work the worlds' subsystems run on the workers, such as terrain chunks, and the running
     * client's own worlds. Sounds and prefabs load at once, so they are never still loading
     */
    [[nodiscard]] bool IsLoading() const;

    /**
     * The session's subsystem or program object of ObjectType: a subsystem such as MInput, MAudio,
     * MPrefabLibrary or MRenderAssets, or what the program made, such as the MRenderer, MWindow,
     * MAssetRegistry, MSettings or MJobSystem; a check failure when there is none
     *
     *     MAudio& Audio = Application.GetSubsystem<MAudio>();
     */
    template <typename ObjectType>
    [[nodiscard]] ObjectType& GetSubsystem()
    {
        return Session.GetSubsystem<ObjectType>();
    }

    /** The session's subsystem or program object of ObjectType, read only; a check failure when there is none */
    template <typename ObjectType>
    [[nodiscard]] const ObjectType& GetSubsystem() const
    {
        return Session.GetSubsystem<ObjectType>();
    }

    /** The UI layer: its style, fonts and notifications */
    [[nodiscard]] class MUIContext& GetUI() { return *UIContext; }

    /** The console: its commands, the engine's and the game's, and its output */
    [[nodiscard]] MConsole& GetConsole() { return Console; }

    /** The modules linked into the program that have startup code, in dependency order */
    [[nodiscard]] const TArray<TUniquePtr<class MModule>>& GetModules() const { return Modules; }

    /** The registries the linked modules filled, frozen once they all registered */
    [[nodiscard]] MRegistries& GetRegistries() { return Registries; }

    /** The benchmark that measures this run, or null when the run is not a benchmark */
    [[nodiscard]] class MBenchmark* GetBenchmark() { return Benchmark.Get(); }

    /** The game's save slots */
    [[nodiscard]] class MSaveGames& GetSaveGames() { return *SaveGames; }

    /** The session: the subsystems that live across every world the application makes, such as when an editor's Play stops and starts */
    [[nodiscard]] MSession& GetSession() { return Session; }

    /** The game's world. The application steps it after the game's own callbacks, and draws its sprites */
    [[nodiscard]] MWorld& GetWorld() { return *GameWorld; }

    /** The component types and scene subsystems that tools can show, edit and save, and that the worlds make; each module registers its own in its Register */
    [[nodiscard]] MComponentRegistry& GetComponentTypes() { return Registries.GetRegistry<MComponentRegistry>(); }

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

    /** Sets Name to Value in Layer and saves the layer's file; a run without that file keeps the change for this run only */
    [[nodiscard]] TResult<void> SetSetting(FStringView Name, FStringView Value, ESettingLayer Layer);

    /** Takes Name's value out of Layer and saves the layer's file, when the run has one */
    [[nodiscard]] TResult<void> ResetSetting(FStringView Name, ESettingLayer Layer);

    /** Adds the entities of the scene asset Scene to the world, after freeing the mesh data that nothing holds. Returns how many. The startup scene loads this way before the client's OnStart */
    TResult<int32> LoadScene(FAssetId Scene);

    /** Shows the background color of the world's scene settings where nothing is drawn. LoadScene does this; whoever fills the world in another way calls it */
    void ApplySceneBackground();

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
        SettingsType Values = SettingsType();
        ENGINE_RETURN_IF_ERROR(ReadGameSettings(GameSettings, FReflection::GetStruct<SettingsType>(), &Values));
        return Values;
    }

    /** The struct the game registered whose table the game settings data file File holds; fails with the file's read
     *  error, or when its one table is not named after such a struct */
    [[nodiscard]] TResult<const struct FStructInfo*> FindGameSettingsStruct(FAssetId File) const;

    /** Reads the game settings data file File into OutValues, an instance of Struct, as the template does; for a tool
     *  that knows the struct only while it runs */
    [[nodiscard]] TResult<void> ReadGameSettings(FAssetId File, const struct FStructInfo& Struct, void* OutValues) const;

    /** Writes Values, an instance of Struct, into the game settings data file File, as one table named after Struct
     *  holding the values that differ from its defaults. Fails when File is not a data asset */
    [[nodiscard]] TResult<void> WriteGameSettings(FAssetId File, const struct FStructInfo& Struct, const void* Values) const;

    /** Names the data file of the game's settings, for an editor whose project names another one */
    void SetGameSettings(FAssetId Id) { GameSettings = Id; }

    /** The command line that the application started with */
    [[nodiscard]] const MCommandLine& GetCommandLine() const { return Desc.CommandLine; }

    /** The scene the run started with: the project's, or the one -Scene or -Golden named; invalid for none */
    [[nodiscard]] FAssetId GetStartupScene() const { return Desc.StartupScene; }

    /** True when the application opened the startup scene and added the input actions itself; false when the client does, as the editor */
    [[nodiscard]] bool SetsUpGame() const { return Desc.bSetUpGame; }

    /** The name of the program, as in its window title */
    [[nodiscard]] const FString& GetTitle() const { return Desc.Title; }

    /** Names the project's .input file, for the next AddProjectInputActions. Project Settings calls it when the project names another */
    void SetProjectInputActions(FAssetId Id) { Desc.InputActions = Id; }

    /** Adds the actions of the project's .input file, when it names one, or logs why it cannot. The application does it
     *  before a game starts, and an editor for each world that it plays */
    void AddProjectInputActions();

    /** Loads another .input asset, Id, and adds its contexts and actions to the input */
    TResult<void> AddInputActions(FAssetId Id);

    /** Frames completed since Run started */
    [[nodiscard]] uint64 GetFrameCount() const { return Clock.GetFrameCount(); }

    /** Seconds of real time since Run started, for what moves in tools, such as an animated thumbnail */
    [[nodiscard]] double GetRunSeconds() const { return Clock.GetRunSeconds(); }

    /** Frames per second, measured over the last half second; 0 until the first half second has passed */
    [[nodiscard]] float GetFrameRate() const { return Clock.GetFrameRate(); }

    /** The most fixed steps the application takes in one frame, to catch up after a slow one */
    [[nodiscard]] int32 GetMaxFixedStepsPerFrame() const { return Settings.GetSettings<FTimeSettings>().MaxStepsPerFrame; }

    /** Seconds that each fixed step advances */
    [[nodiscard]] float GetFixedDeltaTime() const { return 1.0f / Settings.GetSettings<FTimeSettings>().FixedStepRate; }

    /**
     * How far the current frame lies between the last fixed step and the next one, from 0
     * to 1. Positions blended with this value move smoothly when the frame rate and the
     * fixed step rate differ. Read it after the frame's fixed steps, such as in OnUpdate: during
     * them it already holds the frame's final value
     */
    [[nodiscard]] float GetFixedStepAlpha() const { return Clock.GetFixedStepRemainder() / GetFixedDeltaTime(); }

    /** Game time for each second of real time: the setting p.TimeScale */
    [[nodiscard]] float GetTimeScale() const { return Settings.GetSettings<FTimeSettings>().TimeScale; }

    /** Asks the game to start its player at Location, as an editor's Play from Here does; nothing for the game's own start */
    void SetPlayStart(TOptional<FVector> Location) { PlayStart = Location; }

    /** Where the game is asked to start its player; unset for the game's own start. A game that has a player reads it as it starts */
    [[nodiscard]] const TOptional<FVector>& GetPlayStart() const { return PlayStart; }

private:
    /** Constructor */
    explicit MApplication(const FApplicationDesc& InDesc);

    /** Creates every module linked into the program and has each register what it adds, in dependency order; then the registries freeze */
    void StartModules();

    /** Opens the window, starts the renderer and the worker threads */
    [[nodiscard]] TResult<void> StartPlatform();

    /** Opens the project: its assets, the saves, the session and an empty world */
    [[nodiscard]] TResult<void> StartProject();

    /** Seeds the session with the application's objects, then starts it: its registered subsystems initialize in order */
    void StartSession();

    /** Starts the UI layer, the developer tools and the panels the command line asks for */
    [[nodiscard]] TResult<void> StartUI();

    /** Starts the benchmark, loads the startup scene, starts the client and runs the -Exec commands */
    void StartRun(class MApplicationClient& Client);

    /** Runs one frame: the events, the fixed steps, the update, the drawing and the present */
    void RunFrame(class MApplicationClient& Client);

    /** Shows the window once its first frame is there, then closes the splash over it */
    void EndSplash();

    /** Runs the fixed steps that DeltaTime seconds add up to */
    void RunFixedSteps(class MApplicationClient& Client, float DeltaTime);

    /** Runs the once-per-frame update of the client, the world, the audio and the developer tools */
    void UpdateFrame(class MApplicationClient& Client, float DeltaTime, float GameDeltaTime);

    /** Reloads the assets whose files changed, draws the frame and the UI over it */
    void RenderFrame(class MApplicationClient& Client, float DeltaTime);

    /** Draws the game's world into the window's central area, then the client's drawing, its UI and the view tools over it */
    void DrawWorld(class MApplicationClient& Client);

    /** Starts timing Phase of the frame in the benchmark, when there is one */
    void StartBenchmarkPhase(EBenchmarkPhase Phase);

    /** Ends the benchmark's frame, one spent bWaiting for the assets or not, and ends the run when the benchmark is done */
    void EndBenchmarkFrame(bool bWaiting);

    /** Ends a frame of the wait for the assets, and notes in the log and the benchmark how it went once it is over */
    void UpdateLoadWait();

private: // Variables
    /** The settings the application started with */
    FApplicationDesc Desc;

    /** The registries the linked modules fill in their Register; they outlive the UI, which draws their panels */
    MRegistries Registries;

    /** The engine's settings and the game's, kept with the registries */
    MSettings& Settings = Registries.GetRegistry<MSettings>();

    /** The worker threads for loading, decoding and physics; it outlives the worlds */
    TUniquePtr<class MJobSystem> Jobs;

    /** Where the game is asked to start its player, or unset */
    TOptional<FVector> PlayStart;

    /** The view the game's camera culls by while culling is frozen, or unset */
    TOptional<FFrozenCulling> FrozenCulling;

    /** The console, which changes the settings */
    MConsole Console = MConsole(Settings);

    /** The splash while the application starts, or null */
    TUniquePtr<class MSplash> Splash;

    /** The window */
    TUniquePtr<class MWindow> Window;

    /** Draws the frames */
    TUniquePtr<class MRenderer> Renderer;

    /** The index of every asset of the project */
    TUniquePtr<class MAssetRegistry> AssetRegistry;

    /** Reads and shares the CPU data of meshes and height maps, for the render assets and the physics */
    TUniquePtr<class MAssetLoader> AssetLoader;

    /** Measures the run for -Benchmark; null otherwise */
    TUniquePtr<class MBenchmark> Benchmark;

    /** The game's save slots */
    TUniquePtr<class MSaveGames> SaveGames;

    /** The session subsystems, which every world of the application runs, such as the audio and the flipbooks. Declared after Registries, which its tools add panels to, so it ends first */
    MSession Session;

    /** The data file of the game's settings, or invalid when the project names none */
    FAssetId GameSettings;

    /** The UI layer. Lives inside the ImGui context lifetime */
    TUniquePtr<class MUIContext> UIContext;

    /** The game's world, the one world context of a game */
    TUniquePtr<MWorld> GameWorld;

    /** The client Run drives, while it runs */
    class MApplicationClient* RunningClient = nullptr;

    /** The modules linked into the program, in dependency order */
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

    /** The frame loop's time: the frames, the frame rate and the fixed steps */
    MFrameClock Clock;

    /** Ends an automated run at its last frame, and saves and compares that frame */
    TUniquePtr<class MFrameCapture> FrameCapture;

    /** Holds the game's clock while the assets load: from the start of a benchmark or a golden-image test, and before a saved frame; unset otherwise */
    TOptional<MLoadWait> LoadWait;
};
