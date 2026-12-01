#include "Application/Application.h"
#include "Application/Game.h"
#include "Audio/Audio.h"
#include "Audio/Sound.h"
#include "Console/Console.h"
#include "CoreMinimal.h"
#include "Input/Input.h"
#include "MiningAutopilot.h"
#include "MiningRun.h"
#include "MoonMinerContent.h"
#include "Physics2D/Physics2D.h"
#include "Rendering/Font.h"
#include "Rendering/Renderer.h"
#include "Rendering/Texture.h"
#include "UI/UI.h"
#include "UI/UIContext.h"
#include "World/Components.h"
#include "World/Scene.h"
#include "World/Prefab.h"
#include "World/TopDownPlane.h"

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

// Where a rock's ore crystal is: a child entity that shrinks as the rock loses ore
struct FMoonMinerCrystalComponent final
{
    /** The crystal's entity */
    FEntity Crystal{};
};

// What the sounds of a run depend on. The game writes it; its sound behaviour reads it
struct FMoonMinerSoundState final
{
    /** Plays the sounds */
    MAudio* Audio = nullptr;

    /** The sounds */
    const FMoonMinerContent* Content = nullptr;

    /** The run whose sounds play */
    const FMiningRun* Run = nullptr;

    /** True while a run is played; the title screen's run is silent */
    bool bEnabled = false;

    /** The engine's loop and the laser's loop, while they play */
    FSoundHandle Engine{};
    FSoundHandle Laser{};

    /** What the run had at the last step, to hear what changed */
    int32 CarriedOre = 0;
    int32 BankedOre = 0;
    float HitFlashTime = 0.0f;
};

// Plays the sounds of a run from what changed in each step: the engine and the laser loop while
// they run; one ore, banked ore and a debris hit play once, and so does each bump that the
// physics reports between the ship and a rock or a wall
class MMoonMinerSounds final : public MBehaviour
{
public: // Functions
    /** A behaviour that follows State */
    explicit MMoonMinerSounds(FMoonMinerSoundState& InState)
        : State(InState)
    {
    }

    /** Starts and stops the loops, and plays what happened in the step */
    void OnFixedUpdate(MWorld& World, float) override
    {
        if (State.Audio == nullptr || State.Content == nullptr || State.Run == nullptr)
        {
            return;
        }
        const FMiningRunComponent& Run = State.Run->GetState();
        const bool bLive = State.bEnabled && Run.End == ERunEnd::None;
        const FShip Ship = State.Run->GetShip();
        SetLoop(State.Engine, State.Content->ThrustSound, bLive && Ship.bThrusting, 0.45f);
        SetLoop(State.Laser, State.Content->LaserSound, bLive && Run.MiningRock.IsValid(), 0.35f);

        if (bLive && Run.CarriedOre > State.CarriedOre)
        {
            State.Audio->Play(State.Content->OreSound, {.Volume = 0.6f});
        }
        if (bLive && Run.BankedOre > State.BankedOre)
        {
            State.Audio->Play(State.Content->BankSound, {.Volume = 0.7f});
        }
        if (bLive && Run.HitFlashTime > State.HitFlashTime)
        {
            State.Audio->Play(State.Content->HitSound, {.Volume = 0.9f});
        }
        State.CarriedOre = Run.CarriedOre;
        State.BankedOre = Run.BankedOre;
        State.HitFlashTime = Run.HitFlashTime;

        // A bump is louder the faster the ship goes; debris are sensors, whose touch is a hit instead
        const MPhysics2D* const Physics = World.GetSubsystem<MPhysics2D>();
        for (const FContact2D& Contact : Physics != nullptr && bLive ? Physics->GetContacts() : TArrayView<const FContact2D>())
        {
            const FEntity Other = Contact.A == Run.Ship ? Contact.B : (Contact.B == Run.Ship ? Contact.A : FEntity());
            if (Other.IsValid() && !Other.Has<FDebrisComponent>())
            {
                State.Audio->Play(State.Content->BumpSound, {.Volume = FMath::Clamp(Ship.Velocity.Length() / 600.0f, 0.25f, 1.0f) * 0.8f});
            }
        }
    }

private:
    /** Starts the loop Sound in Handle when bOn, and stops it when not */
    void SetLoop(FSoundHandle& Handle, const TSharedPtr<MSound>& Sound, bool bOn, float Volume) const
    {
        if (bOn && !State.Audio->IsPlaying(Handle))
        {
            Handle = State.Audio->Play(Sound, {.Volume = Volume, .bLoop = true});
        }
        else if (!bOn && State.Audio->IsPlaying(Handle))
        {
            State.Audio->Stop(Handle);
        }
    }

private: // Variables
    /** What the sounds follow */
    FMoonMinerSoundState& State;
};

// What the look of the world depends on. The game writes it; its look behaviour reads it
struct FMoonMinerLookState final
{
    /** The run whose entities the look follows */
    const FMiningRun* Run = nullptr;

    /** The camera's entity */
    FEntity Camera{};

    /** The ship's flame, a child of the ship */
    FEntity Flame{};

    /** The ship's look: an instance of the Ship prefab under the ship, with the flame inside it */
    FEntity ShipLook{};

    /** True while the camera follows the ship; false keeps it on the base */
    bool bFollowShip = false;

    /** True while the ship shows */
    bool bShowShip = false;

    /** True while the flame may burn */
    bool bShowFlame = false;

    /** How much of the world fits on the short side of the screen, in centimeters */
    float ViewSize = 3200.0f;

    /** True when the camera must jump to its place instead of gliding there */
    bool bCameraJump = true;

    /** Seconds since the game started, for flickering and turning */
    float ElapsedTime = 0.0f;
};

// The best score of the session. It lives in the session, not in a world, so it lasts through
// every run and, in the editor, from one Play to the next
class MMoonMinerRecords final : public MSubsystem
{
public: // Functions
    /** Keeps Score when it beats the best so far */
    void AddScore(int32 Score) { BestScore = FMath::Max(BestScore, Score); }

    /** The best score so far */
    [[nodiscard]] int32 GetBestScore() const { return BestScore; }

private: // Variables
    /** The best score so far */
    int32 BestScore = 0;
};

// Keeps the look of the world in step with the run: the camera follows the ship, the crystals
// shrink as rocks lose ore, the flame burns while the engine fires, and the base turns. The
// rules never read what it writes
class MMoonMinerLook final : public MBehaviour
{
public: // Functions
    /** A behaviour that follows Look */
    explicit MMoonMinerLook(FMoonMinerLookState& InLook)
        : Look(InLook)
    {
    }

    /** Moves the camera, shows the ship and the flame, and sizes the crystals, after each step of the rules */
    void OnFixedUpdate(MWorld&, float) override
    {
        if (Look.Run == nullptr)
        {
            return;
        }
        const FMiningRunComponent& RunState = Look.Run->GetState();
        const FShip Ship = Look.Run->GetShip();

        FTransformComponent& Camera = Look.Camera.Get<FTransformComponent>();
        Camera.Local.Location = Look.bFollowShip ? FTopDownPlane::FromPlane(Ship.Position) : FVector::Zero();
        Camera.bTeleport = Look.bCameraJump;
        Look.bCameraJump = false;
        Look.Camera.Get<FCameraComponent>().ViewSize = Look.ViewSize;

        Look.ShipLook.Get<FSpriteComponent>().bVisible = Look.bShowShip;
        Look.Flame.Get<FSpriteComponent>().bVisible = Look.bShowFlame && Ship.bThrusting;

        // The crystal shrinks as the rock runs out of ore, and stays upright while the rock spins
        const FQuat Upright = FTopDownPlane::FromPlaneAngle(0.0f);
        for (const FEntity RockEntity : RunState.Rocks)
        {
            const FRockComponent& Rock = RockEntity.Get<FRockComponent>();
            const FEntity Crystal = RockEntity.Get<FMoonMinerCrystalComponent>().Crystal;
            const float OreFraction = static_cast<float>(Rock.Ore) / static_cast<float>(FMath::Max(1, Rock.StartOre));
            const float Size = Rock.Radius * (0.6f + 0.6f * OreFraction);
            Crystal.Get<FSpriteComponent>().Size = {Size, Size};
            Crystal.Get<FTransformComponent>().Local.Rotation = RockEntity.Get<FTransformComponent>().Local.Rotation.Inverse() * Upright;
        }
    }

    /** Flickers the flame and turns the base, each frame */
    void OnUpdate(MWorld&, float) override
    {
        if (Look.Run == nullptr)
        {
            return;
        }

        // The flame's wide end stays on the engine while its length flickers
        const float FlameLength = FlameSpriteSize * (0.85f + 0.15f * FMath::Sin(Look.ElapsedTime * 40.0f));
        Look.Flame.Get<FSpriteComponent>().Size = {FlameLength, FlameSpriteSize * 0.7f};
        Look.Flame.Get<FTransformComponent>().Local.Location = {-(EngineOffset + FlameLength * 0.5f), 0.0f, 0.0f};

        // The base turns with real time, so it is not blended between steps
        FTransformComponent& Base = Look.Run->GetBase().Get<FTransformComponent>();
        Base.Local.Rotation = FTopDownPlane::FromPlaneAngle(Look.ElapsedTime * 0.1f);
        Base.bTeleport = true;
    }

public: // Variables
    /** Size of the flame sprite, in centimeters */
    static constexpr float FlameSpriteSize = 70.0f;

    /** Distance from the ship's center to its engine, in centimeters */
    static constexpr float EngineOffset = 40.0f;

private: // Variables
    /** What the look follows */
    FMoonMinerLookState& Look;
};

// Moon Miner: mine moon rocks, dodge debris, and bring the ore home before the oxygen runs
// out. The rules live in FMiningRun on the application's world; this class turns actions into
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
    static void RegisterComponents(MComponentRegistry& Types)
    {
        Types.Register<FShipComponent>();
        Types.Register<FRockComponent>();
        Types.Register<FMiningRunComponent>();
        Types.Register<FMoonMinerViewComponent>();
    }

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

        // The rules and the look run on the application's world, which steps them
        GameWorld = &Application.GetWorld();
        Prefabs = &Application.GetPrefabs();
        FMiningRun::AddBehaviours(*GameWorld);
        GameWorld->AddBehaviour<MMoonMinerLook>(ETickGroup::PostPhysics, Look);
        GameWorld->AddBehaviour<MMoonMinerSounds>(ETickGroup::PostPhysics, Sounds);
        Run = MakeUnique<FMiningRun>(*GameWorld);
        Look.Run = Run.Get();
        Sounds = {.Audio = &Application.GetAudio(), .Content = &Content.GetValue(), .Run = Run.Get()};
        Records = GameWorld->GetSubsystem<MMoonMinerRecords>();
        if (Records == nullptr)
        {
            Records = &Application.GetSession().AddSubsystem<MMoonMinerRecords>(ETickGroup::PostPhysics);
        }

        // The startup scene's view names the camera and the framing; without a scene, the game makes its own camera
        GameWorld->Each<FMoonMinerViewComponent>(
            [this](FEntity, FMoonMinerViewComponent& View)
            {
                const FEntity Camera = View.Camera.Resolve(*GameWorld);
                if (!Look.Camera.IsValid() && Camera.IsValid() && Camera.Has<FCameraComponent>())
                {
                    Look.Camera = Camera;
                    FlyingViewSize = View.FlyingViewSize;
                    TitleViewSize = View.TitleViewSize;
                }
            });
        if (!Look.Camera.IsValid())
        {
            Look.Camera = GameWorld->CreateEntity("Camera");
            Look.Camera.Add<FCameraComponent>();
        }
        if (!Look.Camera.Has<FTransformComponent>())
        {
            Look.Camera.Add<FTransformComponent>();
        }

        const FCommandLine& CommandLine = Application.GetCommandLine();
        NextSeed = static_cast<uint64>(CommandLine.GetInt("Seed").Get(1));
        ResetRun(NextSeed);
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
                                                                 },
            false);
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

        // The scene's World Settings give the background; without a scene, space is the game's own color
        if (!FScene::FindSettings(*GameWorld).IsValid())
        {
            Application.GetRenderer().SetClearColor(SpaceColor);
        }
        FLog::Info(LogMoonMiner, "Started. Press Enter to play, Escape to quit.");
    }

    void OnFixedUpdate(MApplication& Application, float FixedDeltaTime) override
    {
        if (!Content.IsSet())
        {
            return;
        }

        // The world steps the run after this; here the game reacts to the last step and sets the controls
        if (Run->GetEnd() != ERunEnd::None && State == EMoonMinerState::Playing)
        {
            Records->AddScore(Run->GetScore());
            SetState(Application.GetInput(), EMoonMinerState::GameOver);
            FLog::Info(LogMoonMiner, "The run ended with a score of {}.", Run->GetScore());
        }
        else if (Run->GetEnd() != ERunEnd::None && State == EMoonMinerState::Title)
        {
            ResetRun(NextSeed);
        }

        // The title screen shows the field drifting by; the ship stays still
        FShipControls Controls;
        if (State == EMoonMinerState::Playing)
        {
            Controls = ReadControls(Application.GetInput());
#if !ENGINE_BUILD_SHIPPING
            if (bAutopilot)
            {
                Controls = FMiningAutopilot::Decide(*Run);
            }
#endif
        }
        Run->SetControls(Controls);
        (void)FixedDeltaTime;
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
        Look.ElapsedTime = ElapsedTime;
    }

    void OnRenderBackground(MRenderer& Renderer) override
    {
        if (Content.IsSet())
        {
            ENGINE_TRACE_SCOPE("MoonMiner.DrawStars");
            DrawStars(Renderer, Renderer.GetOutputSize());
        }
    }

    void OnRender(MRenderer& Renderer) override
    {
        if (!Content.IsSet())
        {
            return;
        }

        // The engine drew the world's sprites with the camera; the rings and the HUD go on top
        const FVector2 Viewport = Renderer.GetOutputSize();
        {
            ENGINE_TRACE_SCOPE("MoonMiner.DrawWorld");
            DrawRings(Renderer);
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
        // A run starting or ending is heard; only a played run makes sounds
        if (NewState != State && Sounds.Audio != nullptr && NewState != EMoonMinerState::Title)
        {
            Sounds.Audio->Play(NewState == EMoonMinerState::Playing ? Content.GetValue().StartSound : Content.GetValue().OverSound, {.Volume = 0.6f});
        }
        Sounds.bEnabled = NewState == EMoonMinerState::Playing;
        Look.bCameraJump = Look.bCameraJump || (State == EMoonMinerState::Title) != (NewState == EMoonMinerState::Title);
        State = NewState;
        Look.bFollowShip = State != EMoonMinerState::Title;
        Look.bShowShip = State != EMoonMinerState::Title;
        Look.bShowFlame = State == EMoonMinerState::Playing;
        Look.ViewSize = State == EMoonMinerState::Title ? TitleViewSize : FlyingViewSize;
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

    /** Starts a new run on the world with Seed, and gives its entities their sprites */
    void ResetRun(uint64 Seed)
    {
        Run->Reset(Seed);
        Sounds.CarriedOre = 0;
        Sounds.BankedOre = 0;
        Sounds.HitFlashTime = 0.0f;
        const FMoonMinerContent& Art = Content.GetValue();
        const FMiningRunComponent& RunState = Run->GetState();

        Run->GetBase().Add<FSpriteComponent>({.Texture = Art.Base, .Size = {BaseSpriteSize, BaseSpriteSize}, .DrawOrder = 0});
        for (const FEntity RockEntity : RunState.Rocks)
        {
            const FRockComponent& Rock = RockEntity.Get<FRockComponent>();
            const float Size = Rock.Radius * 2.0f / RockSpriteCoverage;
            RockEntity.Add<FSpriteComponent>({.Texture = Art.GetRockSprite(Rock.Size), .Size = {Size, Size}, .DrawOrder = 10});

            // The crystal is an instance of the Crystal prefab, under the rock
            const TResult<FEntity> Crystal = Prefabs->Instantiate(*GameWorld, Art.CrystalPrefab, RockEntity);
            RockEntity.Add<FMoonMinerCrystalComponent>({.Crystal = Crystal.IsOk() ? *Crystal : FEntity()});
        }
        for (const FEntity Piece : RunState.Debris)
        {
            Piece.Add<FSpriteComponent>({.Texture = Art.Debris, .Size = {DebrisSpriteSize, DebrisSpriteSize}, .DrawOrder = 20});
        }
        // The ship's look is an instance of the Ship prefab, under the ship: its sprite, and the Flame prefab nested inside it
        const TResult<FEntity> ShipLook = Prefabs->Instantiate(*GameWorld, Art.ShipPrefab, RunState.Ship);
        Look.ShipLook = ShipLook.IsOk() ? *ShipLook : FEntity();
        Look.Flame = Look.ShipLook.IsValid() ? Look.ShipLook.FindChild("Flame") : FEntity();
        if (Look.ShipLook.IsValid())
        {
            Look.ShipLook.Get<FSpriteComponent>().bVisible = Look.bShowShip;
        }
        Look.bCameraJump = true;
    }

    /** Starts a new run with the next seed */
    void StartRun(MInput& Input)
    {
        ResetRun(NextSeed);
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

    /** Draws the base ring and the ring around the rock being mined, on top of the world's sprites */
    void DrawRings(MRenderer& Renderer) const
    {
        Renderer.DrawWorldCircle(FVector2::Zero(), FMiningRun::BaseRadius, BaseRingColor);
        if (const TOptional<FOreRock> Target = Run->GetMiningTarget(); Target.IsSet())
        {
            const float Pulse = 0.5f + 0.5f * FMath::Sin(ElapsedTime * 12.0f);
            Renderer.DrawWorldCircle(Blend(Target->PreviousPosition, Target->Position), Target->Radius + 12.0f + Pulse * 6.0f, OreColor);
        }
    }

    /** Draws the oxygen, the ore, the score, the time and the arrow to the base */
    void DrawHud(MRenderer& Renderer, FVector2 Viewport) const
    {
        const FMoonMinerContent& Art = Content.GetValue();

        if (Run->GetHitFlashTime() > 0.0f)
        {
            const float Strength = Run->GetHitFlashTime() / FMiningRun::HitFlashLength;
            Renderer.FillRect(FVector2::Zero(), Viewport, FColor{220, 60, 60, static_cast<uint8>(90.0f * Strength)});
        }

        // Oxygen, top left
        const float OxygenFraction = Run->GetOxygen() / FMiningRun::MaxOxygen;
        const bool bLowOxygen = OxygenFraction < 0.25f;
        const bool bBlinkOff = bLowOxygen && FMath::Sin(ElapsedTime * 10.0f) < 0.0f;
        Renderer.DrawText(*Art.SmallFont, "OXYGEN", {HudMargin, HudMargin}, bBlinkOff ? DangerColor : MutedTextColor);
        const FVector2 BarPosition{HudMargin, HudMargin + 24.0f};
        Renderer.FillRect(BarPosition, {OxygenBarWidth, 14.0f}, PanelColor);
        Renderer.FillRect(BarPosition + FVector2{2.0f, 2.0f}, {(OxygenBarWidth - 4.0f) * OxygenFraction, 10.0f}, bLowOxygen ? DangerColor : OxygenColor);

        Renderer.DrawText(*Art.HudFont, FString::Format("ORE {}", Run->GetCarriedOre()), {HudMargin, HudMargin + 50.0f}, Run->GetCarriedOre() > 0 ? OreColor : TextColor);

        // Score and time, top right
        const FString Score = FString::Format("SCORE {}", Run->GetScore());
        const int32 Seconds = static_cast<int32>(FMath::Floor(Run->GetTimeLeft() + 0.999f));
        const FString Time = FString::Format("{}:{:02}", Seconds / 60, Seconds % 60);
        Renderer.DrawText(*Art.HudFont, Score, {Viewport.X - HudMargin - Renderer.MeasureText(*Art.HudFont, Score).X, HudMargin}, TextColor);
        Renderer.DrawText(*Art.HudFont, Time, {Viewport.X - HudMargin - Renderer.MeasureText(*Art.HudFont, Time).X, HudMargin + 30.0f}, Seconds <= 30 ? WarningColor : MutedTextColor);

        // Messages, bottom center
        FString Message;
        FColor MessageColor = TextColor;
        if (Run->GetBankFlashTime() > 0.0f)
        {
            Message = FString::Format("+{} ORE BANKED", Run->GetLastBankedOre());
            MessageColor = OkColor;
        }
        else if (Run->IsShipInBase())
        {
            Message = Run->GetOxygen() < FMiningRun::MaxOxygen ? "REFILLING OXYGEN" : "AT BASE";
            MessageColor = OxygenColor;
        }
        else if (Run->GetMiningTarget().IsSet())
        {
            Message = "MINING";
            MessageColor = OreColor;
        }
        else if (Run->GetRockInRange().IsSet())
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

        const int32 Meters = static_cast<int32>(Run->GetShip().Position.Length() / 100.0f);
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
        const FStringView Reason = Run->GetEnd() == ERunEnd::OutOfOxygen ? "OUT OF OXYGEN" : "TIME UP";
        DrawCenteredText(Renderer, *Art.TitleFont, Reason, Viewport.X * 0.5f, Top, Run->GetEnd() == ERunEnd::OutOfOxygen ? DangerColor : WarningColor);
        DrawCenteredText(Renderer, *Art.HudFont, FString::Format("ORE BANKED {}", Run->GetBankedOre()), Viewport.X * 0.5f, Top + 100.0f, OreColor);
        DrawCenteredText(Renderer, *Art.HudFont, FString::Format("SCORE {}", Run->GetScore()), Viewport.X * 0.5f, Top + 134.0f, TextColor);
        DrawCenteredText(Renderer, *Art.HudFont, FString::Format("BEST {}", Records->GetBestScore()), Viewport.X * 0.5f, Top + 168.0f, MutedTextColor);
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
        for (const FOreRock& Rock : Run->GetRocks())
        {
            Renderer.DrawWorldCircle(Blend(Rock.PreviousPosition, Rock.Position), Rock.Radius, ColliderColor);
        }
        for (const FDebris& Piece : Run->GetDebris())
        {
            Renderer.DrawWorldCircle(Blend(Piece.PreviousPosition, Piece.Position), FMiningRun::DebrisRadius, ColliderColor);
        }
        if (State != EMoonMinerState::Title)
        {
            const FShip Ship = Run->GetShip();
            Renderer.DrawWorldCircle(Blend(Ship.PreviousPosition, Ship.Position), FMiningRun::ShipRadius, ColliderColor);
        }
    }

    /** Shows the state of the run, for development */
    void DrawDebugPanel()
    {
        if (SUI::BeginProperties("Run"))
        {
            const FShip Ship = Run->GetShip();
            SUI::Property("Next seed");
            SUI::TextMono(FString::Format("{}", NextSeed));
            SUI::Property("Ship");
            SUI::TextMono(FString::Format("{:.0f}, {:.0f} cm", Ship.Position.X, Ship.Position.Y));
            SUI::Property("Speed");
            SUI::Text(FString::Format("{:.0f} cm/s", Ship.Velocity.Length()));
            SUI::Property("Oxygen");
            SUI::Text(FString::Format("{:.1f}", Run->GetOxygen()), Run->GetOxygen() < 25.0f ? EUITone::Warning : EUITone::Normal);
            SUI::Property("Rocks left");
            SUI::Text(FString::Format("{}", Run->GetRocks().Num()));
            SUI::Property("Ore carried / banked");
            SUI::Text(FString::Format("{} / {}", Run->GetCarriedOre(), Run->GetBankedOre()));
            SUI::EndProperties();
        }
    }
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
    TUniquePtr<FMiningRun> Run;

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

    /** The best score of the session, which outlives the game's world */
    MMoonMinerRecords* Records = nullptr;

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
