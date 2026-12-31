#pragma once

#include "Application/Benchmark/Objects/MBenchmark.h"
#include "Application/Console/Objects/MConsole.h"
#include "Application/Objects/MFrameClock.h"
#include "Application/Objects/MLoadWait.h"
#include "Application/Types/ApplicationTypes.h"
#include "Application/Types/FApplicationDesc.h"
#include "Application/Types/FTimeSettings.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Misc/Types/FCommandLine.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Rendering/Types/RenderingTypes.h"
#include "UI/Types/FUIStyle.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

// Runs an application: window, services, project and frame loop
class MApplication final
{
public: // Functions
    /** Starts the platform layer and opens the window; fails with a readable error */
    [[nodiscard]] static TResult<TUniquePtr<MApplication>> Create(const FApplicationDesc& Desc);

    /** Releases the application's world, services and window, in order */
    ~MApplication();

    MApplication(const MApplication&) = delete;
    MApplication& operator=(const MApplication&) = delete;

    /** Shows on the splash what the start does now and its progress */
    void ShowStartStep(FStringView Text, float Progress);

    /** Runs frames until RequestExit is called or the window closes. Returns the process exit code */
    int32 Run(class MApplicationClient& Client);

    /** Finishes the current frame, then leaves Run; a nonzero ExitCode reports a failure */
    void RequestExit(int32 InExitCode = 0);

    /** Ends the game after this update: a game on its own exits, a game playing in the editor stops */
    void QuitGame(int32 InExitCode = 0);

    /** Saves the part of this frame that Picture names, once drawn */
    void SavePicture(const struct FPictureRequest& Picture, TFunction<void(TResult<void>)> OnSaved = {});

    /** Gives OnTaken the part of this frame that Picture names, once drawn; its file is not used */
    void TakePicture(const struct FPictureRequest& Picture, TFunction<void(TResult<struct FImage>)> OnTaken);

    /** Drops the pictures asked for and not taken yet, without telling OnSaved or OnTaken */
    void CancelPictures();

    /** True while something the picture will show still loads; sounds and prefabs load at once */
    [[nodiscard]] bool IsLoading() const;

    /** The session's subsystem or program object of ObjectType */
    template <typename ObjectType>
    [[nodiscard]] ObjectType& GetSubsystem()
    {
        return Session.GetSubsystem<ObjectType>();
    }

    /** The session's subsystem or program object of ObjectType, read only */
    template <typename ObjectType>
    [[nodiscard]] const ObjectType& GetSubsystem() const
    {
        return Session.GetSubsystem<ObjectType>();
    }

    /** The UI layer: its style, fonts and notifications */
    [[nodiscard]] class MUIContext& GetUI() { return *UIContext; }

    /** The console: its commands, the engine's and the game's, and its output */
    [[nodiscard]] MConsole& GetConsole() { return Console; }

    /** The command bar of the developer tools; null in Shipping or without them */
    [[nodiscard]] class WCommandBarWidget* GetCommandBar();

    /** The modules linked into the program that have startup code, in dependency order */
    [[nodiscard]] const TArray<TUniquePtr<class MModule>>& GetModules() const { return Modules; }

    /** The registries the linked modules filled, frozen once they all registered */
    [[nodiscard]] MRegistries& GetRegistries() { return Registries; }

    /** The benchmark that measures this run, or null when the run is not a benchmark */
    [[nodiscard]] class MBenchmark* GetBenchmark() { return Benchmark.Get(); }

    /** The game's save slots */
    [[nodiscard]] class MSaveGames& GetSaveGames() { return *SaveGames; }

    /** The session: subsystems that live across every world the application makes */
    [[nodiscard]] MSession& GetSession() { return Session; }

    /** The game's world, stepped after the game's own callbacks */
    [[nodiscard]] MWorld& GetWorld() { return *GameWorld; }

    /** The component types and world subsystems that tools can show, edit and save */
    [[nodiscard]] MComponentRegistry& GetComponentTypes() { return Registries.GetRegistry<MComponentRegistry>(); }

    /** Stops or resumes stepping the game's world and holds its sounds */
    void SetWorldRunning(bool bRunning);

    /** True while the program is away: its window is minimized, it is in the background of a phone, or the player is in another window and
     * window.PauseWithoutFocus is on. No frame runs then */
    [[nodiscard]] bool IsAway() const { return bAway; }

    /** Goes away for Seconds, as if the window were minimized, to try what the game does then */
    void GoAway(double Seconds);

    /** While the world is stopped, takes the next Count fixed steps of it */
    void StepWorld(int32 Count = 1) { WorldStepsLeft = Count; }

    /** How many steps StepWorld asked for that the world did not take yet */
    [[nodiscard]] int32 GetWorldStepsLeft() const { return WorldStepsLeft; }

    /** True when the world takes a step in the fixed step that runs now */
    [[nodiscard]] bool IsWorldSteppingNow() const { return bWorldRunning || WorldStepsLeft > 0; }

    /** Replaces the game's world with an empty one; session subsystems stay */
    void ResetWorld();

    /** Sets Name to Value in the user's settings, or the player's in a released game, and saves them; a failure shows as a notice */
    void SetUserSetting(FStringView Name, FStringView Value);

    /** Sets Name to Value in Layer and saves the file */
    [[nodiscard]] TResult<void> SetSetting(FStringView Name, FStringView Value, ESettingLayer Layer);

    /** Takes Name's value out of Layer and saves the layer's file, when the run has one */
    [[nodiscard]] TResult<void> ResetSetting(FStringView Name, ESettingLayer Layer);

    /** Adds the entities of the scene Scene to the world and returns how many */
    TResult<int32> LoadScene(FAssetId Scene);

    /** Shows the world's scene background color where nothing is drawn; LoadScene calls it */
    void ApplySceneBackground();

    /** Reads the project's game settings as SettingsType at each call */
    template <typename SettingsType>
    [[nodiscard]] TResult<SettingsType> ReadGameSettings() const
    {
        SettingsType Values = SettingsType();
        ENGINE_RETURN_IF_ERROR(ReadGameSettings(GameSettings, LReflectionLibrary::GetStruct<SettingsType>(), &Values));
        return Values;
    }

    /** The struct whose table the game settings data file File holds */
    [[nodiscard]] TResult<const struct FStructInfo*> FindGameSettingsStruct(FAssetId File) const;

    /** Reads the game settings data file File into OutValues, an instance of Struct */
    [[nodiscard]] TResult<void> ReadGameSettings(FAssetId File, const struct FStructInfo& Struct, void* OutValues) const;

    /** Writes Values, an instance of Struct, to the game settings file */
    [[nodiscard]] TResult<void> WriteGameSettings(FAssetId File, const struct FStructInfo& Struct, const void* Values) const;

    /** Names the data file of the game's settings, for an editor whose project names another one */
    void SetGameSettings(FAssetId Id) { GameSettings = Id; }

    /** The command line that the application started with */
    [[nodiscard]] const FCommandLine& GetCommandLine() const { return Desc.CommandLine; }

    /** True for a machine-started run, such as a test: it reads and keeps nothing that a person chose */
    [[nodiscard]] bool IsAutomated() const { return Desc.IsAutomated(); }

    /** The scene the run started with: the project's, or the one named */
    [[nodiscard]] FAssetId GetStartupScene() const { return Desc.StartupScene; }

    /** True when the application opened the startup scene and added input actions */
    [[nodiscard]] bool SetsUpGame() const { return Desc.bSetUpGame; }

    /** The name of the program, as in its window title */
    [[nodiscard]] const FString& GetTitle() const { return Desc.Title; }

    /** Names the project's .input file for the next AddProjectInputActions */
    void SetProjectInputActions(FAssetId Id) { Desc.InputActions = Id; }

    /** The project's .input file */
    [[nodiscard]] FAssetId GetProjectInputActions() const { return Desc.InputActions; }

    /** Adds the actions of the project's .input file, or logs why it cannot */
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

    /** How far the frame lies between the last fixed step and the next, from 0 to 1 */
    [[nodiscard]] float GetFixedStepAlpha() const { return Clock.GetFixedStepRemainder() / GetFixedDeltaTime(); }

    /** Game time for each second of real time: the setting p.TimeScale */
    [[nodiscard]] float GetTimeScale() const { return Settings.GetSettings<FTimeSettings>().TimeScale; }

    /** Asks the game to start its player at Location, as an editor's Play from Here does */
    void SetPlayStart(TOptional<FVector> Location) { PlayStart = Location; }

    /** Where the game is asked to start its player; unset for the game's own start */
    [[nodiscard]] const TOptional<FVector>& GetPlayStart() const { return PlayStart; }

private:
    /** Constructor */
    explicit MApplication(const FApplicationDesc& InDesc);

    /** Creates each linked module and has it register, in dependency order */
    void StartModules();

    /** Opens the window, starts the renderer, the UI layer and the worker threads */
    [[nodiscard]] TResult<void> StartPlatform();

    /** Opens the project: its assets, the saves, the session and an empty world */
    [[nodiscard]] TResult<void> StartProject();

    /** Seeds the session with the application's objects, then starts it */
    void StartSession();

    /** Loads the layouts, starts the developer tools and opens the panels the command line asks for */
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

    /** Draws the game's world into the central area, then the client's drawing, UI and view tools */
    void DrawWorld(class MApplicationClient& Client);

    /** Starts timing Phase of the frame in the benchmark, when there is one */
    void StartBenchmarkPhase(EBenchmarkPhase Phase);

    /** True while there is a reason to be away */
    [[nodiscard]] bool ShouldBeAway() const;

    /** Tells Client, the world and the session that the program goes away or is back, when that changed */
    void SetAway(class MApplicationClient& Client, bool bInAway);

    /** Ends the benchmark's frame, spent waiting for assets or not; ends the run when it is done */
    void EndBenchmarkFrame(bool bWaiting);

    /** Ends a frame of the wait for the assets */
    void UpdateLoadWait();

private: // Variables
    /** How long the program waits for an event at a time while it is away, in seconds */
    static constexpr double AwayWaitSeconds = 0.1;

    /** The settings the application started with */
    FApplicationDesc Desc;

    /** The registries the linked modules fill in their Register */
    MRegistries Registries;

    /** The engine's settings and the game's, kept with the registries */
    MSettingRegistry& Settings = Registries.GetRegistry<MSettingRegistry>();

    /** The worker threads for loading, decoding and physics; it outlives the worlds */
    TUniquePtr<class MJobSystem> Jobs;

    /** Where the game is asked to start its player, or unset */
    TOptional<FVector> PlayStart;

    /** The view the game's camera culls by while culling is frozen, or unset */
    TOptional<FFrozenCulling> FrozenCulling;

    /** The console, which changes the settings and runs the commands */
    MConsole Console = MConsole(Settings, Registries.GetRegistry<MCommandRegistry>());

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

    /** The session subsystems every world runs; declared after Registries so it ends first */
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

    /** True while the program is away */
    bool bAway = false;

    /** Until when GoAway asked for it, in nanoseconds of the system's steady clock */
    uint64 AwayUntil = 0;

    /** How many of the next fixed steps a stopped world takes */
    int32 WorldStepsLeft = 0;

    /** How far the game's world is drawn from its step before, 0, to its last step, 1; held while it is stopped */
    float WorldBlend = 1.0f;

    /** Draws the game's world */
    TUniquePtr<class MWorldRenderer> WorldRenderer;

#if !ENGINE_BUILD_SHIPPING
    /** The developer tools, unless the description turns them off */
    TUniquePtr<class WDeveloperToolsWidget> DeveloperTools;
#endif

    /** True once RequestExit was called */
    bool bExitRequested = false;

    /** The exit code a game gave QuitGame this frame, until the client hears it */
    TOptional<int32> GameQuit;

    /** What Run returns: 0, or the first nonzero code given to RequestExit */
    int32 ExitCode = 0;

    /** The frame loop's time: the frames, the frame rate and the fixed steps */
    MFrameClock Clock;

    /** Ends an automated run at its last frame, and saves and compares that frame */
    TUniquePtr<class MFrameCapture> FrameCapture;

    /** Holds the game's clock while assets load; unset otherwise */
    TOptional<MLoadWait> LoadWait;
};
