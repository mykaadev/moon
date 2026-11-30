#include "Application/Application.h"
#include "Application/Game.h"
#include "Console/Console.h"
#include "CoreMinimal.h"
#include "Input/Input.h"
#include "MiningAutopilot.h"
#include "MiningRun.h"
#include "MoonMinerContent.h"
#include "Rendering/Font.h"
#include "Rendering/Renderer.h"
#include "Rendering/Texture.h"
#include "UI/UI.h"
#include "UI/UIContext.h"

static constexpr FLogCategory LogMoonMiner{"MoonMiner"};

// One line of the controls list on the title screen
struct FControlHint final
{
    /** The keys */
    FStringView Keys;

    /** What the keys do */
    FStringView Action;
};

// Which screen the game shows
enum class EMoonMinerState : uint8
{
    Title,    // The name and the controls, over a field that plays itself
    Playing,  // A run
    GameOver, // The result of the run
};

// Moon Miner: mine moon rocks, dodge debris, and bring the ore home before the oxygen runs
// out. The rules live in FMiningRun; this class turns keys into controls, switches the
// screens and draws everything
//
// Command-line options:
//   -Play        start a run at once, without the title screen
//   -Seed=N      the seed of the first run; later runs count up from it
//   -Autopilot   the ship flies itself, for automated runs (not in Shipping builds)
class MMoonMinerGame final : public MGame
{
public: // Functions
    //~ Begin MApplicationClient
    void OnStart(MApplication& Application) override
    {
        TResult<FMoonMinerContent> Loaded = FMoonMinerContent::Load(Application);
        if (Loaded.IsError())
        {
            FLog::Error(LogMoonMiner, "{}", Loaded.GetError().Message);
            Application.RequestExit(1);
            return;
        }
        Content = Loaded.StealValue();
        if (const TResult<void> InputReady = SetUpInput(Application); InputReady.IsError())
        {
            FLog::Error(LogMoonMiner, "{}", InputReady.GetError().Message);
            Application.RequestExit(1);
            return;
        }

        const FCommandLine& CommandLine = Application.GetCommandLine();
        NextSeed = static_cast<uint64>(CommandLine.GetInt("Seed").Get(1));
        Run.Reset(NextSeed);
        SetState(Application.GetInput(), EMoonMinerState::Title);
        if (CommandLine.HasFlag("Play"))
        {
            StartRun(Application.GetInput());
        }
#if !ENGINE_BUILD_SHIPPING
        bAutopilot = CommandLine.HasFlag("Autopilot");
        Application.GetUI().GetPanels().Register({
            .Id = "MoonMiner.Run",
            .Title = "Moon Miner",
            .Group = "Moon Miner",
            .Icon = EUIIcon::Moon,
            .DefaultDock = EUIDock::Right,
            .bOpenByDefault = true,
            .Draw = [this]()
            {
                DrawDebugPanel();
            },
        });
        ShowColliders = Application.GetSettings().Register<bool>({
            .Name = "MoonMiner.ShowColliders",
            .Description = "Draw the collision circles of the ship, the rocks and the debris",
        }, false);
        Application.GetConsole().RegisterCommand({
            .Name = "show colliders",
            .Description = "Show or hide the collision circles: MoonMiner.ShowColliders",
            .Run = [this, &Settings = Application.GetSettings()](MConsole& Console, TArrayView<const FString>)
            {
                (void)Settings.SetValue("MoonMiner.ShowColliders", ShowColliders.Get() ? "false" : "true", ESettingLayer::Console);
                Console.Print(FString::Format("Collision circles {}.", ShowColliders.Get() ? "on" : "off"), EConsoleTone::Success);
            },
        });
#endif

        Application.GetRenderer().SetClearColor(SpaceColor);
        FLog::Info(LogMoonMiner, "Started. Press Enter to play, Escape to quit.");
    }

    void OnFixedUpdate(MApplication& Application, float FixedDeltaTime) override
    {
        if (!Content.IsSet())
        {
            return;
        }

        if (State == EMoonMinerState::Playing)
        {
            FShipControls Controls = ReadControls(Application.GetInput());
#if !ENGINE_BUILD_SHIPPING
            if (bAutopilot)
            {
                Controls = FMiningAutopilot::Decide(Run);
            }
#endif
            ENGINE_TRACE_SCOPE("MiningRun.Step");
            Run.Step(Controls, FixedDeltaTime);
            if (Run.GetEnd() != ERunEnd::None)
            {
                BestScore = FMath::Max(BestScore, Run.GetScore());
                SetState(Application.GetInput(), EMoonMinerState::GameOver);
                FLog::Info(LogMoonMiner, "The run ended with a score of {}.", Run.GetScore());
            }
        }
        else if (State == EMoonMinerState::Title)
        {
            // The title screen shows the field drifting by; the ship stays still
            Run.Step(FShipControls(), FixedDeltaTime);
            if (Run.GetEnd() != ERunEnd::None)
            {
                Run.Reset(NextSeed);
            }
        }
    }

    void OnUpdate(MApplication& Application, float DeltaTime) override
    {
        MInput& Input = Application.GetInput();
        if (Input.WasActionPressed(QuitAction))
        {
            Application.RequestExit();
        }
        if (Input.WasActionPressed(StartAction) && State != EMoonMinerState::Playing)
        {
            StartRun(Input);
        }

        FixedStepAlpha = Application.GetFixedStepAlpha();
        ElapsedTime += DeltaTime;
    }

    void OnRender(MRenderer& Renderer) override
    {
        if (!Content.IsSet())
        {
            return;
        }

        const FVector2 Viewport = Renderer.GetOutputSize();
        FCamera2D Camera;
        Camera.Center = State == EMoonMinerState::Title ? FVector2::Zero() : Blend(Run.GetShip().PreviousPosition, Run.GetShip().Position);
        const float WorldOnShortSide = State == EMoonMinerState::Title ? TitleWorldSize : VisibleWorldSize;
        Camera.PixelsPerCentimeter = FMath::Min(Viewport.X, Viewport.Y) / WorldOnShortSide;
        Renderer.SetCamera(Camera);

        {
            ENGINE_TRACE_SCOPE("MoonMiner.DrawWorld");
            DrawStars(Renderer, Viewport);
            DrawWorld(Renderer);
#if !ENGINE_BUILD_SHIPPING
            if (ShowColliders.Get())
            {
                DrawColliders(Renderer);
            }
#endif
        }
        ENGINE_TRACE_SCOPE("MoonMiner.DrawScreen");

        switch (State)
        {
        case EMoonMinerState::Title:    DrawTitle(Renderer, Viewport); break;
        case EMoonMinerState::Playing:  DrawHud(Renderer, Viewport); break;
        case EMoonMinerState::GameOver: DrawGameOver(Renderer, Viewport); break;
        }
    }

    void OnShutdown(MApplication& Application) override
    {
#if !ENGINE_BUILD_SHIPPING
        Application.GetUI().GetPanels().Unregister("MoonMiner.Run");
        Application.GetConsole().UnregisterCommand("show colliders");
        Application.GetSettings().Unregister("MoonMiner.ShowColliders");
#else
        (void)Application;
#endif
    }
    //~ End MApplicationClient

private:
    /** Adds the actions that the startup data names, and finds the ones the game reads */
    TResult<void> SetUpInput(MApplication& Application)
    {
        const TResult<FAssetId> ActionsId = Application.GetStartupData()->GetAssetId("Input.Actions");
        if (ActionsId.IsError())
        {
            return ActionsId.GetError();
        }
        if (const TResult<void> Added = Application.AddInputActions(ActionsId.GetValue()); Added.IsError())
        {
            return Added.GetError();
        }

        MInput& Input = Application.GetInput();
        QuitAction = Input.FindAction("Quit");
        StartAction = Input.FindAction("Start");
        TurnAction = Input.FindAction("Turn");
        ThrustAction = Input.FindAction("Thrust");
        BrakeAction = Input.FindAction("Brake");
        MineAction = Input.FindAction("Mine");
        for (const FInputActionId Action : {QuitAction, StartAction, TurnAction, ThrustAction, BrakeAction, MineAction})
        {
            if (!Action.IsValid())
            {
                return MakeError("The input actions of Moon Miner need Quit, Start, Turn, Thrust, Brake and Mine.");
            }
        }
        (void)Input.ActivateContext(GameContext);
        return {};
    }

    /** Shows another screen, and turns on the input context that it reads */
    void SetState(MInput& Input, EMoonMinerState NewState)
    {
        State = NewState;
        if (State == EMoonMinerState::Playing)
        {
            Input.DeactivateContext(MenuContext);
            (void)Input.ActivateContext(FlightContext);
        }
        else
        {
            Input.DeactivateContext(FlightContext);
            (void)Input.ActivateContext(MenuContext);
        }
    }

    /** Starts a new run with the next seed */
    void StartRun(MInput& Input)
    {
        Run.Reset(NextSeed);
        ++NextSeed;
        SetState(Input, EMoonMinerState::Playing);
    }

    /** The controls that the Flight actions ask for */
    [[nodiscard]] FShipControls ReadControls(const MInput& Input) const
    {
        FShipControls Controls;
        Controls.Turn = Input.GetAxis(TurnAction);
        Controls.bThrust = Input.IsActionActive(ThrustAction);
        Controls.bBrake = Input.IsActionActive(BrakeAction);
        Controls.bMine = Input.IsActionActive(MineAction);
        return Controls;
    }

    /** The point between the previous and the current step that this frame shows */
    [[nodiscard]] FVector2 Blend(FVector2 Previous, FVector2 Current) const
    {
        return Previous + (Current - Previous) * FixedStepAlpha;
    }

    /** The angle between the previous and the current step that this frame shows */
    [[nodiscard]] float Blend(float Previous, float Current) const
    {
        return FMath::Lerp(Previous, Current, FixedStepAlpha);
    }

    /** Draws the stars, which move slower than the world so they seem far away */
    void DrawStars(MRenderer& Renderer, FVector2 Viewport) const
    {
        const FVector2 Center = Renderer.GetCamera().Center * StarParallax;
        const float Scale = Renderer.GetCamera().PixelsPerCentimeter;
        for (int32 Index = 0; Index < StarCount; ++Index)
        {
            // Each star's place and brightness come from its index, so the sky never changes
            FRandomStream Star(static_cast<uint64>(Index) + 7777);
            const FVector2 Position{Star.FloatInRange(-StarFieldHalfSize, StarFieldHalfSize), Star.FloatInRange(-StarFieldHalfSize, StarFieldHalfSize)};
            const FVector2 Screen{
                (Position.X - Center.X) * Scale + Viewport.X * 0.5f,
                (Center.Y - Position.Y) * Scale + Viewport.Y * 0.5f,
            };
            if (Screen.X < 0.0f || Screen.Y < 0.0f || Screen.X > Viewport.X || Screen.Y > Viewport.Y)
            {
                continue;
            }
            const uint8 Brightness = static_cast<uint8>(Star.IntInRange(90, 220));
            const float Size = Star.Chance(0.15f) ? 3.0f : 2.0f;
            Renderer.FillRect(Screen, {Size, Size}, FColor{Brightness, Brightness, static_cast<uint8>(FMath::Min(255, Brightness + 20)), 255});
        }
    }

    /** Draws the base, the rocks, the debris and the ship */
    void DrawWorld(MRenderer& Renderer) const
    {
        const FMoonMinerContent& Art = Content.GetValue();

        Renderer.DrawSprite(*Art.Base, FVector2::Zero(), {BaseSpriteSize, BaseSpriteSize}, ElapsedTime * 0.1f);
        Renderer.DrawWorldCircle(FVector2::Zero(), FMiningRun::BaseRadius, BaseRingColor);

        const FOreRock* const Target = Run.GetMiningTarget();
        for (const FOreRock& Rock : Run.GetRocks())
        {
            const FVector2 Position = Blend(Rock.PreviousPosition, Rock.Position);
            const float Size = Rock.Radius * 2.0f / RockSpriteCoverage;
            Renderer.DrawSprite(Art.GetRockTexture(Rock.Size), Position, {Size, Size}, Blend(Rock.PreviousAngle, Rock.Angle));

            // The crystal shrinks as the rock runs out of ore
            const float OreFraction = static_cast<float>(Rock.Ore) / static_cast<float>(FMath::Max(1, Rock.StartOre));
            const float CrystalSize = Rock.Radius * (0.6f + 0.6f * OreFraction);
            Renderer.DrawSprite(*Art.Ore, Position, {CrystalSize, CrystalSize});

            if (&Rock == Target)
            {
                const float Pulse = 0.5f + 0.5f * FMath::Sin(ElapsedTime * 12.0f);
                Renderer.DrawWorldCircle(Position, Rock.Radius + 12.0f + Pulse * 6.0f, OreColor);
            }
        }

        for (const FDebris& Piece : Run.GetDebris())
        {
            Renderer.DrawSprite(*Art.Debris, Blend(Piece.PreviousPosition, Piece.Position), {DebrisSpriteSize, DebrisSpriteSize}, Blend(Piece.PreviousAngle, Piece.Angle));
        }

        if (State == EMoonMinerState::Title)
        {
            return;
        }

        const FShip& Ship = Run.GetShip();
        const FVector2 ShipPosition = Blend(Ship.PreviousPosition, Ship.Position);
        const float ShipAngle = Blend(Ship.PreviousAngle, Ship.Angle);
        if (Ship.bThrusting && State == EMoonMinerState::Playing)
        {
            // The flame's wide end stays on the engine while its length flickers
            const float FlameLength = FlameSpriteSize * (0.85f + 0.15f * FMath::Sin(ElapsedTime * 40.0f));
            const FVector2 FlameCenter = ShipPosition - FVector2::FromAngle(ShipAngle) * (EngineOffset + FlameLength * 0.5f);
            Renderer.DrawSprite(*Art.Flame, FlameCenter, {FlameLength, FlameSpriteSize * 0.7f}, ShipAngle);
        }
        Renderer.DrawSprite(*Art.Ship, ShipPosition, {ShipSpriteSize, ShipSpriteSize}, ShipAngle);
    }

    /** Draws the oxygen, the ore, the score, the time and the arrow to the base */
    void DrawHud(MRenderer& Renderer, FVector2 Viewport) const
    {
        const FMoonMinerContent& Art = Content.GetValue();

        if (Run.GetHitFlashTime() > 0.0f)
        {
            const float Strength = Run.GetHitFlashTime() / FMiningRun::HitFlashLength;
            Renderer.FillRect(FVector2::Zero(), Viewport, FColor{220, 60, 60, static_cast<uint8>(90.0f * Strength)});
        }

        // Oxygen, top left
        const float OxygenFraction = Run.GetOxygen() / FMiningRun::MaxOxygen;
        const bool bLowOxygen = OxygenFraction < 0.25f;
        const bool bBlinkOff = bLowOxygen && FMath::Sin(ElapsedTime * 10.0f) < 0.0f;
        Renderer.DrawText(*Art.SmallFont, "OXYGEN", {HudMargin, HudMargin}, bBlinkOff ? DangerColor : MutedTextColor);
        const FVector2 BarPosition{HudMargin, HudMargin + 24.0f};
        Renderer.FillRect(BarPosition, {OxygenBarWidth, 14.0f}, PanelColor);
        Renderer.FillRect(BarPosition + FVector2{2.0f, 2.0f}, {(OxygenBarWidth - 4.0f) * OxygenFraction, 10.0f}, bLowOxygen ? DangerColor : OxygenColor);

        Renderer.DrawText(*Art.HudFont, FString::Format("ORE {}", Run.GetCarriedOre()), {HudMargin, HudMargin + 50.0f}, Run.GetCarriedOre() > 0 ? OreColor : TextColor);

        // Score and time, top right
        const FString Score = FString::Format("SCORE {}", Run.GetScore());
        const int32 Seconds = static_cast<int32>(FMath::Floor(Run.GetTimeLeft() + 0.999f));
        const FString Time = FString::Format("{}:{:02}", Seconds / 60, Seconds % 60);
        Renderer.DrawText(*Art.HudFont, Score, {Viewport.X - HudMargin - Renderer.MeasureText(*Art.HudFont, Score).X, HudMargin}, TextColor);
        Renderer.DrawText(*Art.HudFont, Time, {Viewport.X - HudMargin - Renderer.MeasureText(*Art.HudFont, Time).X, HudMargin + 30.0f}, Seconds <= 30 ? WarningColor : MutedTextColor);

        // Messages, bottom center
        FString Message;
        FColor MessageColor = TextColor;
        if (Run.GetBankFlashTime() > 0.0f)
        {
            Message = FString::Format("+{} ORE BANKED", Run.GetLastBankedOre());
            MessageColor = OkColor;
        }
        else if (Run.IsShipInBase())
        {
            Message = Run.GetOxygen() < FMiningRun::MaxOxygen ? "REFILLING OXYGEN" : "AT BASE";
            MessageColor = OxygenColor;
        }
        else if (Run.GetMiningTarget() != nullptr)
        {
            Message = "MINING";
            MessageColor = OreColor;
        }
        else if (Run.GetRockInRange() != nullptr)
        {
            Message = "HOLD SPACE TO MINE";
        }
        if (!Message.IsEmpty())
        {
            DrawCenteredText(Renderer, *Art.HudFont, Message, Viewport.X * 0.5f, Viewport.Y - HudMargin - 40.0f, MessageColor);
        }

        DrawBaseArrow(Renderer, Viewport);
    }

    /** Draws an arrow at the screen edge that points to the base, while the base is off screen */
    void DrawBaseArrow(MRenderer& Renderer, FVector2 Viewport) const
    {
        const FMoonMinerContent& Art = Content.GetValue();
        const FVector2 BaseOnScreen = Renderer.GetCamera().WorldToScreen(FVector2::Zero(), Viewport);
        const float Reach = FMiningRun::BaseRadius * Renderer.GetCamera().PixelsPerCentimeter;
        if (BaseOnScreen.X > -Reach && BaseOnScreen.Y > -Reach && BaseOnScreen.X < Viewport.X + Reach && BaseOnScreen.Y < Viewport.Y + Reach)
        {
            return;
        }

        // Screen Y points down, so the screen angle uses -Y
        const FVector2 Half = Viewport * 0.5f;
        const FVector2 Direction = (BaseOnScreen - Half).GetSafeNormal();
        const float EdgeX = (Half.X - ArrowInset) / FMath::Max(FMath::Abs(Direction.X), FMath::SmallNumber);
        const float EdgeY = (Half.Y - ArrowInset) / FMath::Max(FMath::Abs(Direction.Y), FMath::SmallNumber);
        const FVector2 ArrowCenter = Half + Direction * FMath::Min(EdgeX, EdgeY);
        const float ScreenAngle = FMath::Atan2(-Direction.Y, Direction.X);
        Renderer.DrawTexture(*Art.Arrow, ArrowCenter - FVector2{ArrowSize, ArrowSize} * 0.5f, {ArrowSize, ArrowSize}, ScreenAngle, OxygenColor);

        const int32 Meters = static_cast<int32>(Run.GetShip().Position.Length() / 100.0f);
        const FString Label = FString::Format("BASE {} m", Meters);
        const FVector2 LabelPosition = ArrowCenter - Direction * 46.0f;
        DrawCenteredText(Renderer, *Art.SmallFont, Label, LabelPosition.X, LabelPosition.Y - 8.0f, OxygenColor);
    }

    /** Draws the name of the game, the controls and the prompt to start */
    void DrawTitle(MRenderer& Renderer, FVector2 Viewport) const
    {
        const FMoonMinerContent& Art = Content.GetValue();
        Renderer.FillRect(FVector2::Zero(), Viewport, ShadeColor);

        const float CenterX = Viewport.X * 0.5f;
        const float Top = Viewport.Y * 0.2f;
        DrawCenteredText(Renderer, *Art.TitleFont, "MOON MINER", CenterX, Top, TextColor);
        DrawCenteredText(Renderer, *Art.HudFont, "Mine ore. Dodge debris.", CenterX, Top + 90.0f, MutedTextColor);
        DrawCenteredText(Renderer, *Art.HudFont, "Get home before the oxygen runs out.", CenterX, Top + 118.0f, MutedTextColor);

        // Keys end at the center line; actions start at it
        static constexpr FControlHint ControlHints[] = {
            {"W / Up", "thrust"},
            {"A D / Left Right", "turn"},
            {"S / Down", "brake"},
            {"Space (hold)", "mine"},
            {"Escape", "quit"},
        };
        float LineY = Top + 180.0f;
        for (const FControlHint& Hint : ControlHints)
        {
            Renderer.DrawText(*Art.SmallFont, Hint.Keys, {FMath::Floor(CenterX - 12.0f - Renderer.MeasureText(*Art.SmallFont, Hint.Keys).X), LineY}, TextColor);
            Renderer.DrawText(*Art.SmallFont, Hint.Action, {CenterX + 12.0f, LineY}, MutedTextColor);
            LineY += 24.0f;
        }

        const bool bBlinkOn = FMath::Sin(ElapsedTime * 4.0f) > -0.3f;
        if (bBlinkOn)
        {
            DrawCenteredText(Renderer, *Art.HudFont, "PRESS ENTER TO START", Viewport.X * 0.5f, LineY + 40.0f, OreColor);
        }
    }

    /** Draws the result of the run and the prompt to play again */
    void DrawGameOver(MRenderer& Renderer, FVector2 Viewport) const
    {
        const FMoonMinerContent& Art = Content.GetValue();
        Renderer.FillRect(FVector2::Zero(), Viewport, ShadeColor);

        const float Top = Viewport.Y * 0.28f;
        const FStringView Reason = Run.GetEnd() == ERunEnd::OutOfOxygen ? "OUT OF OXYGEN" : "TIME UP";
        DrawCenteredText(Renderer, *Art.TitleFont, Reason, Viewport.X * 0.5f, Top, Run.GetEnd() == ERunEnd::OutOfOxygen ? DangerColor : WarningColor);
        DrawCenteredText(Renderer, *Art.HudFont, FString::Format("ORE BANKED {}", Run.GetBankedOre()), Viewport.X * 0.5f, Top + 100.0f, OreColor);
        DrawCenteredText(Renderer, *Art.HudFont, FString::Format("SCORE {}", Run.GetScore()), Viewport.X * 0.5f, Top + 134.0f, TextColor);
        DrawCenteredText(Renderer, *Art.HudFont, FString::Format("BEST {}", BestScore), Viewport.X * 0.5f, Top + 168.0f, MutedTextColor);
        DrawCenteredText(Renderer, *Art.HudFont, "PRESS ENTER TO PLAY AGAIN", Viewport.X * 0.5f, Top + 240.0f, OreColor);
    }

    /** Draws Text with its top edge at Top, centered on CenterX */
    static void DrawCenteredText(MRenderer& Renderer, const MFont& Font, FStringView Text, float CenterX, float Top, FColor Color)
    {
        const FVector2 Size = Renderer.MeasureText(Font, Text);
        Renderer.DrawText(Font, Text, {FMath::Floor(CenterX - Size.X * 0.5f), Top}, Color);
    }

#if !ENGINE_BUILD_SHIPPING
    /** Draws the circles that the rules test for collisions, for development */
    void DrawColliders(MRenderer& Renderer) const
    {
        for (const FOreRock& Rock : Run.GetRocks())
        {
            Renderer.DrawWorldCircle(Blend(Rock.PreviousPosition, Rock.Position), Rock.Radius, ColliderColor);
        }
        for (const FDebris& Piece : Run.GetDebris())
        {
            Renderer.DrawWorldCircle(Blend(Piece.PreviousPosition, Piece.Position), FMiningRun::DebrisRadius, ColliderColor);
        }
        if (State != EMoonMinerState::Title)
        {
            const FShip& Ship = Run.GetShip();
            Renderer.DrawWorldCircle(Blend(Ship.PreviousPosition, Ship.Position), FMiningRun::ShipRadius, ColliderColor);
        }
    }

    /** Shows the state of the run, for development */
    void DrawDebugPanel()
    {
        if (FUI::BeginProperties("Run"))
        {
            const FShip& Ship = Run.GetShip();
            FUI::Property("Next seed");
            FUI::TextMono(FString::Format("{}", NextSeed));
            FUI::Property("Ship");
            FUI::TextMono(FString::Format("{:.0f}, {:.0f} cm", Ship.Position.X, Ship.Position.Y));
            FUI::Property("Speed");
            FUI::Text(FString::Format("{:.0f} cm/s", Ship.Velocity.Length()));
            FUI::Property("Oxygen");
            FUI::Text(FString::Format("{:.1f}", Run.GetOxygen()), Run.GetOxygen() < 25.0f ? EUITone::Warning : EUITone::Normal);
            FUI::Property("Rocks left");
            FUI::Text(FString::Format("{}", Run.GetRocks().Num()));
            FUI::Property("Ore carried / banked");
            FUI::Text(FString::Format("{} / {}", Run.GetCarriedOre(), Run.GetBankedOre()));
            FUI::EndProperties();
        }
    }
#endif

private: // Variables
    /** World that the shorter side of the window shows during a run, in centimeters */
    static constexpr float VisibleWorldSize = 1500.0f;

    /** World that the shorter side of the window shows on the title screen, in centimeters */
    static constexpr float TitleWorldSize = 3200.0f;

    /** Drawn size of the ship, in centimeters */
    static constexpr float ShipSpriteSize = 125.0f;

    /** Drawn length of the engine flame, in centimeters */
    static constexpr float FlameSpriteSize = 70.0f;

    /** Distance from the ship's center to its engine, in centimeters */
    static constexpr float EngineOffset = 40.0f;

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

    /** The current run */
    FMiningRun Run;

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

    /** The best score in this session */
    int32 BestScore = 0;

    /** How far this frame lies between the last two fixed steps, from 0 to 1 */
    float FixedStepAlpha = 0.0f;

    /** Seconds since the game started, for blinking and pulsing */
    float ElapsedTime = 0.0f;

#if !ENGINE_BUILD_SHIPPING
    /** True when the ship flies itself */
    bool bAutopilot = false;

    /** MoonMiner.ShowColliders: draw the collision circles */
    TSetting<bool> ShowColliders;

    /** The color of the collision circles */
    static constexpr FColor ColliderColor{125, 203, 154, 220};
#endif
};

IMPLEMENT_GAME(MMoonMinerGame)
