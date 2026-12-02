#include "Game/MMoonMinerGame.h"

#include "World/Library/FTopDownPlane.h"


void MMoonMinerGame::RegisterComponents(MComponentRegistry& Types)
{
    Types.Register<FShipComponent>();
    Types.Register<FRockComponent>();
    Types.Register<FMiningRunComponent>();
    Types.Register<FMoonMinerViewComponent>();
}

void MMoonMinerGame::OnStart(MApplication& Application)
{
    TResult<FMoonMinerContent> Loaded = FMoonMinerContents::Load(Application);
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

    // An editor's Play from Here starts the ship at that place, inside the world's edge
    if (const TOptional<FVector>& Start = Application.GetPlayStart(); Start.IsSet())
    {
        const FVector2 Place = FTopDownPlane::ToPlane(Start.GetValue());
        const float Limit = MMiningRun::WorldHalfSize - MMiningRun::ShipRadius;
        ShipStart = FVector2{FMath::Clamp(Place.X, -Limit, Limit), FMath::Clamp(Place.Y, -Limit, Limit)};
    }

    // The rules and the look run on the application's world, which steps them
    GameWorld = &Application.GetWorld();
    Prefabs = &Application.GetPrefabs();
    MMiningRun::AddBehaviours(*GameWorld);
    GameWorld->AddBehaviour<MMoonMinerLook>(ETickGroup::PostPhysics, Look);
    GameWorld->AddBehaviour<MMoonMinerSounds>(ETickGroup::PostPhysics, Sounds);
    Run = MakeUnique<MMiningRun>(*GameWorld);
    Look.Run = Run.Get();
    Sounds = {.Audio = &Application.GetAudio(), .Content = &Content.GetValue(), .Run = Run.Get()};
    Records = GameWorld->GetSubsystem<MMoonMinerRecords>();
    if (Records == nullptr)
    {
        Records = &Application.GetSession().AddSubsystem<MMoonMinerRecords>(ETickGroup::PostPhysics);
    }

    // The startup scene's view names the camera and the framing; without a scene, the game makes its own camera
    GameWorld->Each<FMoonMinerViewComponent>(
        [this](MEntity, FMoonMinerViewComponent& View)
        {
            const MEntity Camera = View.Camera.Resolve(*GameWorld);
            if (!Look.Camera.IsValid() && Camera.IsValid() && Camera.Has<FCameraComponent>())
            {
                Look.Camera = Camera;
                FlyingViewSize = View.FlyingViewSize;
                TitleViewSize = View.TitleViewSize;
                Look.SpeedZoom = View.SpeedZoom;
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

    const MCommandLine& CommandLine = Application.GetCommandLine();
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

    // The game's own debug drawing, which the console's show and the viewport's Show menu switch with the engine's
    if (MDebugDraw* const Debug = GameWorld->GetSubsystem<MDebugDraw>())
    {
        Debug->AddCategory({.Name = FString(MMoonMinerLook::MiningRangeCategory), .Label = "Mining Range", .Group = "Moon Miner", .Color = FColor::FromHex(0xF2A27E)});
    }
#endif

    // The scene's World Settings give the background; without a scene, space is the game's own color
    if (!FScene::FindSettings(*GameWorld).IsValid())
    {
        Application.GetRenderer().SetClearColor(SpaceColor);
    }
    FLog::Info(LogMoonMiner, "Started. Press Enter to play, Escape to quit.");
}

void MMoonMinerGame::OnFixedUpdate(MApplication& Application, float FixedDeltaTime)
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

void MMoonMinerGame::OnUpdate(MApplication& Application, float DeltaTime)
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

void MMoonMinerGame::OnRenderBackground(MRenderer& Renderer)
{
    if (Content.IsSet())
    {
        ENGINE_TRACE_SCOPE("MoonMiner.DrawStars");
        DrawStars(Renderer, Renderer.GetOutputSize());
    }
}

void MMoonMinerGame::OnRender(MRenderer& Renderer)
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
    }
    ENGINE_TRACE_SCOPE("MoonMiner.DrawScreen");

    switch (State)
    {
    case EMoonMinerState::Title:    DrawTitle(Renderer, Viewport); break;
    case EMoonMinerState::Playing:  DrawHud(Renderer, Viewport); break;
    case EMoonMinerState::GameOver: DrawGameOver(Renderer, Viewport); break;
    }
}

void MMoonMinerGame::OnShutdown(MApplication& Application)
{
#if !ENGINE_BUILD_SHIPPING
    Application.GetUI().GetPanels().Unregister("MoonMiner.Run");
#else
    (void)Application;
#endif
}

TResult<void> MMoonMinerGame::SetUpInput(MApplication& Application)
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

void MMoonMinerGame::SetState(MInput& Input, EMoonMinerState NewState)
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

void MMoonMinerGame::ResetRun(uint64 Seed)
{
    Run->Reset(Seed);
    if (ShipStart.IsSet())
    {
        FTransformComponent& Ship = Run->GetState().Ship.Get<FTransformComponent>();
        Ship.Local.Location = FTopDownPlane::FromPlane(ShipStart.GetValue(), Ship.Local.Location.Z);
    }
    Sounds.CarriedOre = 0;
    Sounds.BankedOre = 0;
    Sounds.HitFlashTime = 0.0f;
    const FMoonMinerContent& Art = Content.GetValue();
    const FMiningRunComponent& RunState = Run->GetState();

    Run->GetBase().Add<FSpriteComponent>({.Texture = Art.Base, .Size = {BaseSpriteSize, BaseSpriteSize}, .DrawOrder = 0});
    for (const MEntity RockEntity : RunState.Rocks)
    {
        const FRockComponent& Rock = RockEntity.Get<FRockComponent>();
        const float Size = Rock.Radius * 2.0f / RockSpriteCoverage;
        RockEntity.Add<FSpriteComponent>({.Texture = FMoonMinerContents::GetRockSprite(Art, Rock.Size), .Size = {Size, Size}, .DrawOrder = 10});

        // The crystal is an instance of the Crystal prefab, under the rock
        const TResult<MEntity> Crystal = Prefabs->Instantiate(*GameWorld, Art.CrystalPrefab, RockEntity);
        RockEntity.Add<FMoonMinerCrystalComponent>({.Crystal = Crystal.IsOk() ? *Crystal : MEntity()});
    }
    for (const MEntity Piece : RunState.Debris)
    {
        Piece.Add<FSpriteComponent>({.Texture = Art.Debris, .Size = {DebrisSpriteSize, DebrisSpriteSize}, .DrawOrder = 20});
    }
    // The ship's look is an instance of the Ship prefab, under the ship: its sprite, and the Flame prefab nested inside it
    const TResult<MEntity> ShipLook = Prefabs->Instantiate(*GameWorld, Art.ShipPrefab, RunState.Ship);
    Look.ShipLook = ShipLook.IsOk() ? *ShipLook : MEntity();
    Look.Flame = Look.ShipLook.IsValid() ? Look.ShipLook.FindChild("Flame") : MEntity();
    if (Look.ShipLook.IsValid())
    {
        Look.ShipLook.Get<FSpriteComponent>().bVisible = Look.bShowShip;
    }
    Look.bCameraJump = true;
}

void MMoonMinerGame::StartRun(MInput& Input)
{
    ResetRun(NextSeed);
    ++NextSeed;
    SetState(Input, EMoonMinerState::Playing);
}

FShipControls MMoonMinerGame::ReadControls(const MInput& Input) const
{
    FShipControls Controls;
    Controls.Turn = Input.GetAxis(TurnAction);
    Controls.bThrust = Input.IsActionActive(ThrustAction);
    Controls.bBrake = Input.IsActionActive(BrakeAction);
    Controls.bMine = Input.IsActionActive(MineAction);
    return Controls;
}

FVector2 MMoonMinerGame::Blend(FVector2 Previous, FVector2 Current) const
{
    return Previous + (Current - Previous) * FixedStepAlpha;
}

float MMoonMinerGame::Blend(float Previous, float Current) const
{
    return FMath::Lerp(Previous, Current, FixedStepAlpha);
}

void MMoonMinerGame::DrawStars(MRenderer& Renderer, FVector2 Viewport) const
{
    const FVector2 Center = Renderer.GetCamera().Center * StarParallax;
    const float Scale = Renderer.GetCamera().PixelsPerCentimeter;
    for (int32 Index = 0; Index < StarCount; ++Index)
    {
        // Each star's place and brightness come from its index, so the sky never changes
        MRandomStream Star(static_cast<uint64>(Index) + 7777);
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

void MMoonMinerGame::DrawRings(MRenderer& Renderer) const
{
    Renderer.DrawWorldCircle(FVector2::Zero(), MMiningRun::BaseRadius, BaseRingColor);
    if (const TOptional<FOreRock> Target = Run->GetMiningTarget(); Target.IsSet())
    {
        const float Pulse = 0.5f + 0.5f * FMath::Sin(ElapsedTime * 12.0f);
        Renderer.DrawWorldCircle(Blend(Target->PreviousPosition, Target->Position), Target->Radius + 12.0f + Pulse * 6.0f, OreColor);
    }
}

void MMoonMinerGame::DrawHud(MRenderer& Renderer, FVector2 Viewport) const
{
    const FMoonMinerContent& Art = Content.GetValue();

    if (Run->GetHitFlashTime() > 0.0f)
    {
        const float Strength = Run->GetHitFlashTime() / MMiningRun::HitFlashLength;
        Renderer.FillRect(FVector2::Zero(), Viewport, FColor{220, 60, 60, static_cast<uint8>(90.0f * Strength)});
    }

    // Oxygen, top left
    const float OxygenFraction = Run->GetOxygen() / MMiningRun::MaxOxygen;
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
        Message = Run->GetOxygen() < MMiningRun::MaxOxygen ? "REFILLING OXYGEN" : "AT BASE";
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

void MMoonMinerGame::DrawBaseArrow(MRenderer& Renderer, FVector2 Viewport) const
{
    const FMoonMinerContent& Art = Content.GetValue();
    const FVector2 BaseOnScreen = Renderer.GetCamera().WorldToScreen(FVector2::Zero(), Viewport);
    const float Reach = MMiningRun::BaseRadius * Renderer.GetCamera().PixelsPerCentimeter;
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

void MMoonMinerGame::DrawTitle(MRenderer& Renderer, FVector2 Viewport) const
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

void MMoonMinerGame::DrawGameOver(MRenderer& Renderer, FVector2 Viewport) const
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

void MMoonMinerGame::DrawCenteredText(MRenderer& Renderer, const MFont& Font, FStringView Text, float CenterX, float Top, FColor Color)
{
    const FVector2 Size = Renderer.MeasureText(Font, Text);
    Renderer.DrawText(Font, Text, {FMath::Floor(CenterX - Size.X * 0.5f), Top}, Color);
}

#if !ENGINE_BUILD_SHIPPING
void MMoonMinerGame::DrawDebugPanel()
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

IMPLEMENT_GAME(MMoonMinerGame)
