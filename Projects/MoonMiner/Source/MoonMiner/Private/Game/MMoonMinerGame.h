#pragma once

#include "Application/MGame.h"
#include "Content/Data/FMoonMinerContent.h"
#include "CoreMinimal.h"
#include "Game/GameTypes.h"
#include "Input/InputTypes.h"
#include "Look/Data/FMoonMinerLookState.h"
#include "Run/Components/MiningComponents.h"

// Moon Miner: mine moon rocks, dodge debris, and bring the ore home before the oxygen runs
// out. The rules run on the application's world; the game turns actions into controls,
// switches the screens and draws the stars and the HUD
//
// Command-line options:
//   -Play        start a run at once, without the title screen
//   -Seed=N      the seed of the first run; later runs count up from it
//   -Autopilot   the ship flies itself, for automated runs (not in Shipping builds)
//   -Rocks=N     N rocks; the field grows with them, so they stay as far apart
//   -Debris=N    N pieces of debris
//   -Benchmark   the engine's benchmark: the ship flies itself without running out of oxygen, run after run
class MMoonMinerGame final : public MGame
{
public: // Functions
    //~ Begin MApplicationClient
    void OnStart(MApplication& Application) override;

    void OnFixedUpdate(MApplication& Application, float FixedDeltaTime) override;

    void OnUpdate(MApplication& Application, float DeltaTime) override;

    void OnRenderBackground(MRenderer& Renderer) override;

    void OnRender(MRenderer& Renderer) override;

    void OnDrawUI(SUIPainter& Painter, const TOptional<FCameraView>& CameraView) override;

    void OnShutdown(MApplication& Application) override;
    //~ End MApplicationClient

private:
    /** Finds the startup scene's view, and loads its content, screens and input actions */
    TResult<void> LoadView(MApplication& Application);

    /** Loads the HUD, the title and the game-over screens that the view names */
    TResult<void> LoadScreens(MApplication& Application);

    /** Adds the actions that the view names, and checks that the game's are there */
    TResult<void> SetUpInput(MApplication& Application);

    /** Keeps an editor's Play from Here place as the ship's start, inside the world's edge */
    void SetUpPlayStart(MApplication& Application);

    /** Adds the run, the look and the records, and finds or makes the camera */
    void SetUpWorld(MApplication& Application);

    /** Applies -Rocks and -Debris to the scene's field, and for a benchmark, oxygen that never runs out */
    void SetUpField(MApplication& Application);

    /** Registers the debug panel and the game's debug drawing categories */
    void RegisterDebugTools(MApplication& Application);

    /** Registers the console cheat that puts ore in the hold */
    void RegisterCheats(MApplication& Application);

    /** Runs the give ore cheat with the console's Arguments */
    void GiveOre(class MConsole& Console, TArrayView<const FString> Arguments);

    /** Shows another screen, and turns on the input context that it reads */
    void SetState(class MInput& Input, EMoonMinerState NewState);

    /** Starts a new run on the world with Seed, and moves the ship to the play start */
    void ResetRun(uint64 Seed);

    /** Starts a new run with the next seed */
    void StartRun(class MInput& Input);

    /** Reacts to the end of a run: the next run for a benchmark, the game-over screen for a player, a new field on the title */
    void EndRun(class MInput& Input);

    /** Moves the menu's focus and chooses its button, on the title and game-over screens */
    void UpdateMenu(MApplication& Application, class MInput& Input);

    /** The point between the previous and the current step that this frame shows */
    [[nodiscard]] FVector2 Blend(FVector2 Previous, FVector2 Current) const;

    /** Draws the stars, which move slower than the world so they seem far away */
    void DrawStars(MRenderer& Renderer, FVector2 Viewport) const;

    /** Draws the base ring and the ring around the rock being mined, on top of the world's sprites */
    void DrawRings(MRenderer& Renderer) const;

    /** Draws the oxygen, the ore, the score, the time and the arrow to the base, seen through CameraView */
    void DrawHud(SUIPainter& Painter, const TOptional<FCameraView>& CameraView) const;

    /** Adds the HUD's message at the bottom, by what the ship does, to Bindings */
    void AddHudMessage(struct FWidgetBindings& Bindings) const;

    /** Draws an arrow at the screen edge that points to the base, while CameraView shows the base off screen */
    void DrawBaseArrow(SUIPainter& Painter, const TOptional<FCameraView>& CameraView) const;

    /** Draws the title screen: the name of the game, the controls and the menu */
    void DrawTitle(SUIPainter& Painter) const;

    /** Draws the result of the run and the menu */
    void DrawGameOver(SUIPainter& Painter) const;

    /** The color that the HUD's style names Color.<Name> */
    [[nodiscard]] FColor GetColor(FStringView Name) const;

#if !ENGINE_BUILD_SHIPPING
    /** Shows the state of the run, for development */
    void DrawDebugPanel();
#endif

private: // Variables
    /** How far inside the world's edge a ship started by Play from Here stays, in centimeters */
    static constexpr float ShipStartMargin = 50.0f;

    /** Number of stars */
    static constexpr int32 StarCount = 500;

    /** Half the size of the star field, in centimeters */
    static constexpr float StarFieldHalfSize = 3000.0f;

    /** How fast the stars move compared to the world, from 0 to 1 */
    static constexpr float StarParallax = 0.4f;

    /** Size of the arrow to the base, in units of the HUD */
    static constexpr float ArrowSize = 44.0f;

    /** Distance from the arrow to the screen edge, in units of the HUD */
    static constexpr float ArrowInset = 40.0f;

    /** Distance from the arrow to its label, in units of the HUD */
    static constexpr float ArrowLabelGap = 46.0f;

    /** The input context that is always on: Quit */
    static constexpr FStringView GameContext = "Game";

    /** The input context of the title and game-over screens: Start */
    static constexpr FStringView MenuContext = "Menu";

    /** The input context of a run: Turn, Thrust, Brake, Mine */
    static constexpr FStringView FlightContext = "Flight";

    /** The actions the game's .input file must have */
    static constexpr FStringView RequiredActions[] = {
        "Quit", "Start", "MenuUp", "MenuDown", "Turn", "Thrust", "Brake", "Mine"};

    /** The id of the debug panel */
    static constexpr FStringView DebugPanelId = "MoonMiner.Run";

    /** The console cheat that puts ore in the hold */
    static constexpr FStringView GiveOreCommand = "give ore";

    /** The most ore that the cheat puts in the hold at once */
    static constexpr int64 MaxGivenOre = 1000;

    /** The most rocks or debris -Rocks and -Debris make */
    static constexpr int64 MaxFieldCount = 100000;

    /** How the startup scene frames the game, and the HUD's assets */
    FMoonMinerViewComponent View;

    /** The arrow texture and the sounds. Empty when they did not load */
    TOptional<FMoonMinerContent> Content;

    /** The HUD, the title and the game-over screens */
    FMoonMinerScreens Screens;

    /** Plays the start and game-over sounds */
    class MAudio* Audio = nullptr;

    /** The player's input, whose bindings the screens name */
    const class MInput* PlayerInput = nullptr;

    /** The project's prefabs, which make the run's entities */
    class MPrefabLibrary* Prefabs = nullptr;

    /** The application's world, where the run lives */
    class MWorld* GameWorld = nullptr;

    /** The current run, on the world */
    class MMiningRun* Run = nullptr;

    /** The best score of the session, which outlives the game's world */
    class MMoonMinerRecords* Records = nullptr;

    /** The engine's benchmark when the run is one, or null */
    class MBenchmark* Benchmark = nullptr;

    /** What the look subsystem follows */
    FMoonMinerLookState Look;

    /** Which screen the game shows */
    EMoonMinerState State = EMoonMinerState::Title;

    /** Leaves the game */
    FInputActionId QuitAction;

    /** Starts a run, or chooses the menu's focused button */
    FInputActionId StartAction;

    /** Moves up a menu */
    FInputActionId MenuUpAction;

    /** Moves down a menu */
    FInputActionId MenuDownAction;

    /** Mines the rock in range, for the hint that names its keys */
    FInputActionId MineAction;

    /** The seed of the next run */
    uint64 NextSeed = 1;

    /** Where each run starts the ship, when the editor plays from a place in the view; unset for the base */
    TOptional<FVector2> ShipStart;

    /** How far this frame lies between the last two fixed steps, from 0 to 1 */
    float FixedStepAlpha = 0.0f;

    /** Seconds since the game started, for blinking and pulsing */
    float ElapsedTime = 0.0f;

    /** True when the ship flies itself */
    bool bAutopilot = false;
};
