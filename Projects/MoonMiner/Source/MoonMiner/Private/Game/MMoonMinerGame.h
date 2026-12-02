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
#include "Rendering/MFont.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Run/MMiningRun.h"
#include "Scenes/Library/FScene.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "World/Library/FTopDownPlane.h"
#include "Game/GameTypes.h"
#include "Look/MMoonMinerLook.h"
#include "Records/MMoonMinerRecords.h"
#include "Sounds/MMoonMinerSounds.h"

// Moon Miner: mine moon rocks, dodge debris, and bring the ore home before the oxygen runs
// out. The rules live in MMiningRun on the application's world; this class turns actions into
// controls, switches the screens, dresses the run's entities with sprites, and draws the stars
// and the HUD
//
// Command-line options:
//   -Play        start a run at once, without the title screen
//   -Seed=N      the seed of the first run; later runs count up from it
//   -Autopilot   the ship flies itself, for automated runs (not in Shipping builds)
class MMoonMinerGame final : public MGame
{
public: // Functions
    /** The game's components, which the editor shows and edits in Details, and scenes save */
    static void RegisterComponents(MComponentRegistry& Types);

    //~ Begin MApplicationClient
    void OnStart(MApplication& Application) override;

    void OnFixedUpdate(MApplication& Application, float FixedDeltaTime) override;

    void OnUpdate(MApplication& Application, float DeltaTime) override;

    void OnRenderBackground(MRenderer& Renderer) override;

    void OnRender(MRenderer& Renderer) override;

    void OnShutdown(MApplication& Application) override;
    //~ End MApplicationClient

private:
    /** Adds the actions that the startup data names, and finds the ones the game reads */
    TResult<void> SetUpInput(MApplication& Application);

    /** Shows another screen, and turns on the input context that it reads */
    void SetState(MInput& Input, EMoonMinerState NewState);

    /** Starts a new run on the world with Seed, and gives its entities their sprites */
    void ResetRun(uint64 Seed);

    /** Starts a new run with the next seed */
    void StartRun(MInput& Input);

    /** The controls that the Flight actions ask for */
    [[nodiscard]] FShipControls ReadControls(const MInput& Input) const;

    /** The point between the previous and the current step that this frame shows */
    [[nodiscard]] FVector2 Blend(FVector2 Previous, FVector2 Current) const;

    /** The angle between the previous and the current step that this frame shows */
    [[nodiscard]] float Blend(float Previous, float Current) const;

    /** Draws the stars, which move slower than the world so they seem far away */
    void DrawStars(MRenderer& Renderer, FVector2 Viewport) const;

    /** Draws the base ring and the ring around the rock being mined, on top of the world's sprites */
    void DrawRings(MRenderer& Renderer) const;

    /** Draws the oxygen, the ore, the score, the time and the arrow to the base */
    void DrawHud(MRenderer& Renderer, FVector2 Viewport) const;

    /** Draws an arrow at the screen edge that points to the base, while the base is off screen */
    void DrawBaseArrow(MRenderer& Renderer, FVector2 Viewport) const;

    /** Draws the name of the game, the controls and the prompt to start */
    void DrawTitle(MRenderer& Renderer, FVector2 Viewport) const;

    /** Draws the result of the run and the prompt to play again */
    void DrawGameOver(MRenderer& Renderer, FVector2 Viewport) const;

    /** Draws Text with its top edge at Top, centered on CenterX */
    static void DrawCenteredText(MRenderer& Renderer, const MFont& Font, FStringView Text, float CenterX, float Top, FColor Color);

#if !ENGINE_BUILD_SHIPPING
    /** Shows the state of the run, for development */
    void DrawDebugPanel();
#endif

private: // Variables
    /** World that the shorter side of the window shows during a run and on the title screen, in centimeters; the scene's view sets them */
    float FlyingViewSize = 1500.0f;
    float TitleViewSize = 3200.0f;

    /** Drawn size of a debris piece, in centimeters */
    static constexpr float DebrisSpriteSize = 60.0f;

    /** Drawn size of the base station, in centimeters */
    static constexpr float BaseSpriteSize = 560.0f;

    /** Share of a rock sprite that the rock fills, from 0 to 1 */
    static constexpr float RockSpriteCoverage = 0.88f;

    /** Number of stars */
    static constexpr int32 StarCount = 500;

    /** Half the size of the star field, in centimeters */
    static constexpr float StarFieldHalfSize = 3000.0f;

    /** How fast the stars move compared to the world, from 0 to 1 */
    static constexpr float StarParallax = 0.4f;

    /** Distance from the HUD to the screen edge, in pixels */
    static constexpr float HudMargin = 20.0f;

    /** Width of the oxygen bar, in pixels */
    static constexpr float OxygenBarWidth = 260.0f;

    /** Size of the arrow to the base, in pixels */
    static constexpr float ArrowSize = 44.0f;

    /** Distance from the arrow to the screen edge, in pixels */
    static constexpr float ArrowInset = 40.0f;

    /** Color of space */
    static constexpr FColor SpaceColor{10, 12, 18, 255};

    /** Color that dims the field behind the title and the result */
    static constexpr FColor ShadeColor{10, 12, 18, 170};

    /** Color of the HUD panels */
    static constexpr FColor PanelColor{24, 27, 33, 220};

    /** Color of the main text */
    static constexpr FColor TextColor{228, 231, 236, 255};

    /** Color of less important text */
    static constexpr FColor MutedTextColor{160, 167, 180, 255};

    /** Color of ore, mining and the start prompt */
    static constexpr FColor OreColor{240, 172, 70, 255};

    /** Color of oxygen and the base */
    static constexpr FColor OxygenColor{120, 205, 225, 255};

    /** Color of the base ring */
    static constexpr FColor BaseRingColor{120, 205, 225, 140};

    /** Color of good news */
    static constexpr FColor OkColor{125, 203, 154, 255};

    /** Color of warnings */
    static constexpr FColor WarningColor{230, 176, 97, 255};

    /** Color of danger */
    static constexpr FColor DangerColor{238, 125, 134, 255};

    /** The textures and fonts. Empty when they did not load */
    TOptional<FMoonMinerContent> Content;

    /** The project's prefabs, which make the crystals and the flame */
    MPrefabLibrary* Prefabs = nullptr;

    /** The application's world, where the run lives */
    MWorld* GameWorld = nullptr;

    /** The current run, on the world */
    TUniquePtr<MMiningRun> Run;

    /** What the look behaviour follows */
    FMoonMinerLookState Look;

    /** What the sound behaviour follows */
    FMoonMinerSoundState Sounds;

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

    /** Starts a run */
    FInputActionId StartAction;

    /** Turns the ship: positive turns left */
    FInputActionId TurnAction;

    /** Pushes the ship forward */
    FInputActionId ThrustAction;

    /** Slows the ship down */
    FInputActionId BrakeAction;

    /** Runs the mining laser */
    FInputActionId MineAction;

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

#if !ENGINE_BUILD_SHIPPING
    /** True when the ship flies itself */
    bool bAutopilot = false;

#endif
};
