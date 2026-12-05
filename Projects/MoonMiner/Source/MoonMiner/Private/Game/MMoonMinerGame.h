#pragma once

#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "Audio/MAudio.h"
#include "Audio/MSound.h"
#include "Autopilot/Library/FMiningAutopilot.h"
#include "Components/Data/Components.h"
#include "Console/MConsole.h"
#include "Content/Library/FMoonMinerContents.h"
#include "CoreMinimal.h"
#include "Debug/MDebugDraw.h"
#include "Input/MInput.h"
#include "Physics2D/MPhysics2D.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Run/MMiningRun.h"
#include "Scenes/Library/FScene.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "World/FScenePlane.h"
#include "Game/GameTypes.h"
#include "Look/MMoonMinerLook.h"
#include "Records/MMoonMinerRecords.h"

// Moon Miner: mine moon rocks, dodge debris, and bring the ore home before the oxygen runs
// out. The rules live in MMiningRun on the application's world; this class turns actions into
// controls, switches the screens, dresses the run's entities with sprites, and draws the stars
// and the HUD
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
    /** Registers the game's components with Types */
    static void RegisterComponents(MComponentRegistry& Types);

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
    /** Adds the actions that the view names, and checks that the game's are there */
    TResult<void> SetUpInput(MApplication& Application);

    /** Loads the HUD, the title and the game-over screens that the view names */
    TResult<void> LoadScreens(MApplication& Application);

    /** Shows another screen, and turns on the input context that it reads */
    void SetState(MInput& Input, EMoonMinerState NewState);

    /** Starts a new run on the world with Seed, and gives its entities their sprites */
    void ResetRun(uint64 Seed);

    /** Applies -Rocks and -Debris to the scene's field, and for a benchmark, oxygen that never runs out */
    void SetUpField(MApplication& Application);

    /** Starts a new run with the next seed */
    void StartRun(MInput& Input);


    /** The point between the previous and the current step that this frame shows */
    [[nodiscard]] FVector2 Blend(FVector2 Previous, FVector2 Current) const;

    /** The angle between the previous and the current step that this frame shows */
    [[nodiscard]] float Blend(float Previous, float Current) const;

    /** Draws the stars, which move slower than the world so they seem far away */
    void DrawStars(MRenderer& Renderer, FVector2 Viewport) const;

    /** Draws the base ring and the ring around the rock being mined, on top of the world's sprites */
    void DrawRings(MRenderer& Renderer) const;

    /** Draws the oxygen, the ore, the score, the time and the arrow to the base, seen through CameraView */
    void DrawHud(SUIPainter& Painter, const TOptional<FCameraView>& CameraView) const;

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
    /** How the startup scene frames the game, and the HUD's assets */
    FMoonMinerViewComponent View;

    /** Plays the start and game-over sounds */
    MAudio* Audio = nullptr;

    /** The player's input, whose bindings the screens name */
    const MInput* PlayerInput = nullptr;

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

    /** The arrow texture and the sounds. Empty when they did not load */
    TOptional<FMoonMinerContent> Content;

    /** The project's prefabs, which make the crystals and the flame */
    MPrefabLibrary* Prefabs = nullptr;

    /** The application's world, where the run lives */
    MWorld* GameWorld = nullptr;

    /** The current run, on the world */
    MMiningRun* Run = nullptr;

    /** What the look behavior follows */
    FMoonMinerLookState Look;

    /** Which screen the game shows */
    EMoonMinerState State = EMoonMinerState::Title;

    /** The input context that is always on: Quit */
    static constexpr FStringView GameContext = "Game";

    /** The input context of the title and game-over screens: Start */
    static constexpr FStringView MenuContext = "Menu";

    /** The input context of a run: Turn, Thrust, Brake, Mine */
    static constexpr FStringView FlightContext = "Flight";

    /** Leaves the game */
    FInputActionId QuitAction;

    /** Starts a run, or chooses the menu's focused button */
    FInputActionId StartAction;

    /** Move up and down a menu */
    FInputActionId MenuUpAction;
    FInputActionId MenuDownAction;

    /** The HUD, the title and the game-over screens */
    FMoonMinerScreens Screens;

    /** The seed of the next run */
    uint64 NextSeed = 1;

    /** Where each run starts the ship, when the editor plays from a place in the view; unset for the base */
    TOptional<FVector2> ShipStart;

    /** The best score of the session, which outlives the game's world */
    MMoonMinerRecords* Records = nullptr;

    /** How far this frame lies between the last two fixed steps, from 0 to 1 */
    float FixedStepAlpha = 0.0f;

    /** Seconds since the game started, for blinking and pulsing */
    float ElapsedTime = 0.0f;

    /** The console cheat that puts ore in the hold */
    static constexpr FStringView GiveOreCommand = "give ore";

    /** The most rocks or debris -Rocks and -Debris make */
    static constexpr int64 MaxFieldCount = 100000;

    /** True when the ship flies itself */
    bool bAutopilot = false;

    /** The engine's benchmark when the run is one, or null */
    class MBenchmark* Benchmark = nullptr;
};
