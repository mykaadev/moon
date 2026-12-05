#include "Game/MMoonMinerGame.h"

#include "Benchmark/MBenchmark.h"

#include "UI/Widgets/SUIPainter.h"

#include "Audio/MSoundPlayer.h"
#include "FMoonMinerTypes.h"
#include "GameUI/Library/FWidgetKeys.h"
#include "GameUI/MWidgetScreen.h"
#include "Rocks/MRock.h"

#include "World/FScenePlane.h"


void MMoonMinerGame::RegisterComponents(MComponentRegistry& Types)
{
    FMoonMinerTypes::Register(Types);
}

void MMoonMinerGame::OnStart(MApplication& Application)
{
    // The startup scene's view names the camera, the framing and the HUD's assets
    GameWorld = &Application.GetWorld();
    Prefabs = &Application.GetPrefabs();
    Audio = &Application.GetAudio();
    PlayerInput = &Application.GetInput();
    bool bFoundView = false;
    GameWorld->Each<FMoonMinerViewComponent>([this, &bFoundView](MEntity, const FMoonMinerViewComponent& Found)
    {
        View = bFoundView ? View : Found;
        bFoundView = true;
    });
    TResult<FMoonMinerContent> Loaded = bFoundView ? FMoonMinerContents::Load(Application.GetAssets(), View) : TResult<FMoonMinerContent>(MakeError("The startup scene needs an entity with a Moon Miner View."));
    if (Loaded.IsError())
    {
        FLog::Error(LogMoonMiner, "{}", Loaded.GetError().Message);
        Application.RequestExit(1);
        return;
    }
    Content = Loaded.StealValue();
    if (const TResult<void> ScreensReady = LoadScreens(Application); ScreensReady.IsError())
    {
        FLog::Error(LogMoonMiner, "{}", ScreensReady.GetError().Message);
        Application.RequestExit(1);
        return;
    }
    if (const TResult<void> InputReady = SetUpInput(Application); InputReady.IsError())
    {
        FLog::Error(LogMoonMiner, "{}", InputReady.GetError().Message);
        Application.RequestExit(1);
        return;
    }

    // An editor's Play from Here starts the ship at that place, inside the world's edge
    if (const TOptional<FVector>& Start = Application.GetPlayStart(); Start.IsSet())
    {
        const FVector2 Place = FScenePlane::Of(*GameWorld).ToPlane(Start.GetValue());
        const float Limit = FScene::GetSettings<FMiningRunSettings>(*GameWorld).WorldHalfSize - ShipStartMargin;
        ShipStart = FVector2{FMath::Clamp(Place.X, -Limit, Limit), FMath::Clamp(Place.Y, -Limit, Limit)};
    }

    // The rules and the look run on the application's world, which steps them
    Run = &MMiningRun::AddSubsystems(*GameWorld, *Prefabs);
    GameWorld->AddSubsystem<MMoonMinerLook>(ETickGroup::PostPhysics, Look);
    Look.Run = Run;
    Records = GameWorld->GetSubsystem<MMoonMinerRecords>();
    if (Records == nullptr)
    {
        Records = &Application.GetSession().AddSubsystem<MMoonMinerRecords>(ETickGroup::PostPhysics, Application.GetSaveGames());
    }

    // Without a camera of its own in the scene, the game makes one
    const MEntity Camera = View.Camera.Resolve(*GameWorld);
    if (Camera.IsValid() && Camera.Has<FCameraComponent>())
    {
        Look.Camera = Camera;
    }
    Look.SpeedZoom = View.SpeedZoom;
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
    Benchmark = Application.GetBenchmark();
    SetUpField(Application);
    ResetRun(NextSeed);
    SetState(Application.GetInput(), EMoonMinerState::Title);
    if (CommandLine.HasFlag("Play") || Benchmark != nullptr)
    {
        StartRun(Application.GetInput());
    }
    bAutopilot = Benchmark != nullptr;
#if !ENGINE_BUILD_SHIPPING
    bAutopilot = bAutopilot || CommandLine.HasFlag("Autopilot");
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
        Debug->AddCategory({.Name = FString(MMiningRun::DebrisHitsCategory), .Label = "Debris Hits", .Group = "Moon Miner", .Color = FColor::FromHex(0xE06C75)});
    }
#endif
    // A cheat for trying the base and the score: ore in the hold at once
    Application.GetConsole().RegisterCommand({
        .Name = FString(GiveOreCommand),
        .Arguments = "<count>",
        .Description = "Put ore in the ship's hold",
        .bCheat = true,
        .Run = [this](MConsole& Console, TArrayView<const FString> Arguments)
        {
            const TOptional<int64> Count = Arguments.IsEmpty() ? TOptional<int64>() : Arguments[0].View().ToInt64();
            if (!Count.IsSet() || Count.GetValue() <= 0 || !Run->IsActive())
            {
                Console.Print("give ore takes a count above 0, during a run.", EConsoleTone::Error);
                return;
            }
            Run->AddCarriedOre(static_cast<int32>(FMath::Min(Count.GetValue(), int64{1000})));
            Console.Print(FString::Format("The hold has {} ore.", Run->GetCarriedOre()));
        },
    });
    FLog::Info(LogMoonMiner, "Started. Press Enter to play, Escape to quit.");
}

void MMoonMinerGame::OnFixedUpdate(MApplication& Application, float FixedDeltaTime)
{
    if (!Content.IsSet())
    {
        return;
    }

    // The world steps the run after this; here the game reacts to the last step and sets the controls
    if (Run->GetEnd() != ERunEnd::None && State == EMoonMinerState::Playing && Benchmark != nullptr)
    {
        // A benchmark plays run after run until it has measured enough
        StartRun(Application.GetInput());
    }
    else if (Run->GetEnd() != ERunEnd::None && State == EMoonMinerState::Playing)
    {
        Records->AddScore(Run->GetScore());
        SetState(Application.GetInput(), EMoonMinerState::GameOver);
        FLog::Info(LogMoonMiner, "The run ended with a score of {}.", Run->GetScore());
    }
    else if (Run->GetEnd() != ERunEnd::None && State == EMoonMinerState::Title)
    {
        ResetRun(NextSeed);
    }

    // The title screen shows the field drifting by; the ship stays still. While playing, the ship reads the player's actions
    Run->SetPlayerControlled(State == EMoonMinerState::Playing);
    if (State == EMoonMinerState::Playing && bAutopilot)
    {
        Run->SetControls(FMiningAutopilot::Decide(*Run));
    }
    (void)FixedDeltaTime;
}

void MMoonMinerGame::OnUpdate(MApplication& Application, float DeltaTime)
{
    MInput& Input = Application.GetInput();
    if (Input.WasActionPressed(QuitAction))
    {
        Application.RequestExit();
    }
    // The title's and the game-over screen's menus: up and down move, Start chooses
    if (State != EMoonMinerState::Playing && Screens.Title.IsValid())
    {
        MWidgetScreen& Menu = State == EMoonMinerState::Title ? *Screens.Title : *Screens.GameOver;
        if (Input.WasActionPressed(MenuUpAction))
        {
            Menu.MoveFocus(-1);
        }
        if (Input.WasActionPressed(MenuDownAction))
        {
            Menu.MoveFocus(1);
        }
        const FString& Clicked = Menu.GetClickedButton();
        if (Input.WasActionPressed(StartAction) || !Clicked.IsEmpty())
        {
            if ((Clicked.IsEmpty() ? Menu.GetFocusedButton() : Clicked) == "Quit")
            {
                Application.RequestExit();
            }
            else
            {
                StartRun(Input);
            }
        }
    }

    FixedStepAlpha = Application.GetFixedStepAlpha();
    ElapsedTime += DeltaTime;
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

    // The engine drew the world's sprites with the camera; the rings go on top
    ENGINE_TRACE_SCOPE("MoonMiner.DrawWorld");
    DrawRings(Renderer);
    ShownCamera = Renderer.GetCamera();
    ShownPicture = Renderer.GetOutputSize();
}

void MMoonMinerGame::OnDrawUI(SUIPainter& Painter)
{
    if (!Content.IsSet())
    {
        return;
    }
    ENGINE_TRACE_SCOPE("MoonMiner.DrawScreen");
    switch (State)
    {
    case EMoonMinerState::Title:    DrawTitle(Painter); break;
    case EMoonMinerState::Playing:  DrawHud(Painter); break;
    case EMoonMinerState::GameOver: DrawGameOver(Painter); break;
    }
}

void MMoonMinerGame::OnShutdown(MApplication& Application)
{
    Application.GetConsole().UnregisterCommand(GiveOreCommand);
#if !ENGINE_BUILD_SHIPPING
    Application.GetUI().GetPanels().Unregister("MoonMiner.Run");
#endif
}

TResult<void> MMoonMinerGame::LoadScreens(MApplication& Application)
{
    TUniquePtr<MWidgetScreen>* const Targets[] = {&Screens.Hud, &Screens.Title, &Screens.GameOver};
    const FAssetId Ids[] = {View.HudScreen, View.TitleScreen, View.GameOverScreen};
    for (int32 Index = 0; Index < 3; ++Index)
    {
        TResult<TUniquePtr<MWidgetScreen>> Loaded = MWidgetScreen::Load(Application.GetAssets(), Application.GetUI(), Ids[Index]);
        if (Loaded.IsError())
        {
            return Loaded.GetError();
        }
        *Targets[Index] = Loaded.StealValue();
    }
    return {};
}

TResult<void> MMoonMinerGame::SetUpInput(MApplication& Application)
{
    if (const TResult<void> Added = Application.AddInputActions(View.InputActions); Added.IsError())
    {
        return Added.GetError();
    }

    MInput& Input = Application.GetInput();
    QuitAction = Input.FindAction("Quit");
    StartAction = Input.FindAction("Start");
    MenuUpAction = Input.FindAction("MenuUp");
    MenuDownAction = Input.FindAction("MenuDown");
    for (const FInputActionId Action : {QuitAction, StartAction, MenuUpAction, MenuDownAction, Input.FindAction("Turn"), Input.FindAction("Thrust"), Input.FindAction("Brake"), Input.FindAction("Mine")})
    {
        if (!Action.IsValid())
        {
            return MakeError("The input actions of Moon Miner need Quit, Start, MenuUp, MenuDown, Turn, Thrust, Brake and Mine.");
        }
    }
    (void)Input.ActivateContext(GameContext);
    return {};
}

void MMoonMinerGame::SetState(MInput& Input, EMoonMinerState NewState)
{
    // Only a played run makes sounds, and its start and end are heard
    if (MSoundPlayer* const Sounds = GameWorld->GetSubsystem<MSoundPlayer>())
    {
        Sounds->SetMuted(NewState != EMoonMinerState::Playing);
    }
    if (NewState != State && NewState != EMoonMinerState::Title && Audio != nullptr)
    {
        const bool bStart = NewState == EMoonMinerState::Playing;
        Audio->Play(bStart ? Content->StartSound : Content->OverSound, {.Volume = bStart ? View.StartSound.Volume : View.OverSound.Volume, .Bus = "UI"});
    }
    Look.bCameraJump = Look.bCameraJump || (State == EMoonMinerState::Title) != (NewState == EMoonMinerState::Title);
    State = NewState;
    Look.bFollowShip = State != EMoonMinerState::Title;
    Look.bShowShip = State != EMoonMinerState::Title;
    Look.ViewSize = State == EMoonMinerState::Title ? View.TitleViewSize : View.FlyingViewSize;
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
    if (const TResult<void> Reset = Run->Reset(Seed); Reset.IsError())
    {
        FLog::Error(LogMoonMiner, "{}", Reset.GetError().Message);
        return;
    }
    if (ShipStart.IsSet())
    {
        FTransformComponent& Ship = Run->GetState().Ship.Edit<FTransformComponent>();
        const FScenePlane Plane = FScenePlane::Of(*GameWorld);
        Ship.Local.Location = Plane.FromPlane(ShipStart.GetValue(), Plane.GetDepth(Ship.Local.Location));
    }
    Look.ShipLook = Run->GetState().Ship.FindChild("Look");
    Look.ShipLook.Edit<FSpriteComponent>().bVisible = Look.bShowShip;
    Look.bCameraJump = true;
}

void MMoonMinerGame::SetUpField(MApplication& Application)
{
    const MCommandLine& CommandLine = Application.GetCommandLine();
    const TOptional<int64> Rocks = CommandLine.GetInt("Rocks");
    const TOptional<int64> Debris = CommandLine.GetInt("Debris");
    if (!Rocks.IsSet() && !Debris.IsSet() && Benchmark == nullptr)
    {
        return;
    }
    const MEntity SceneSettings = FScene::FindSettings(*GameWorld);
    FMiningRunSettings* const Field = SceneSettings.IsValid() ? SceneSettings.FindToEdit<FMiningRunSettings>() : nullptr;
    if (Field == nullptr)
    {
        FLog::Warning(LogMoonMiner, "The scene has no Mining Run settings, so -Rocks, -Debris and -Benchmark leave the field as it is.");
        return;
    }

    // More rocks get a larger field, at the same number of rocks per square meter
    if (Rocks.IsSet())
    {
        const int32 Count = static_cast<int32>(FMath::Clamp(Rocks.GetValue(), int64{0}, MaxFieldCount));
        if (Count > Field->RockCount && Field->RockCount > 0)
        {
            Field->WorldHalfSize *= FMath::Sqrt(static_cast<float>(Count) / static_cast<float>(Field->RockCount));
        }
        Field->RockCount = Count;
    }
    if (Debris.IsSet())
    {
        Field->DebrisCount = static_cast<int32>(FMath::Clamp(Debris.GetValue(), int64{0}, MaxFieldCount));
    }
    if (Benchmark != nullptr)
    {
        Field->bInfiniteOxygen = true;
        Benchmark->AddNote("Rocks", FString::Format("{}", Field->RockCount));
        Benchmark->AddNote("Debris", FString::Format("{}", Field->DebrisCount));
        Benchmark->AddNote("FieldWidthMeters", FString::Format("{:.0f}", Field->WorldHalfSize * 2.0f / 100.0f));
        Benchmark->AddNote("Seed", FString::Format("{}", NextSeed));
    }
}

void MMoonMinerGame::StartRun(MInput& Input)
{
    ResetRun(NextSeed);
    ++NextSeed;
    SetState(Input, EMoonMinerState::Playing);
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
    const FVector2 Center = Renderer.GetCamera().GetPlaneCenter() * StarParallax;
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
    Renderer.DrawWorldCircle(FVector2::Zero(), Run->GetSettings().BaseRadius, GetColor("BaseRing"));
    if (const TOptional<FOreRock> Target = Run->GetMiningTarget(); Target.IsSet())
    {
        const float Pulse = 0.5f + 0.5f * FMath::Sin(ElapsedTime * 12.0f);
        Renderer.DrawWorldCircle(Blend(Target->PreviousPosition, Target->Position), Target->Radius + 12.0f + Pulse * 6.0f, GetColor("Ore"));
    }
}

void MMoonMinerGame::DrawHud(SUIPainter& Painter) const
{
    // The HUD's look is in UI/Hud.widget; the game tells it the numbers and which colors show
    FWidgetBindings Bindings;
    const float OxygenFraction = Run->GetOxygen() / Run->GetSettings().MaxOxygen;
    const bool bLowOxygen = OxygenFraction < 0.25f;
    const bool bBlinkOff = bLowOxygen && FMath::Sin(ElapsedTime * 10.0f) < 0.0f;
    const int32 Seconds = static_cast<int32>(FMath::Floor(Run->GetTimeLeft() + 0.999f));
    Bindings.Numbers.Add("Oxygen", OxygenFraction);
    Bindings.Numbers.Add("Full", 1.0f);
    Bindings.Colors.Add("OxygenLabel", bBlinkOff ? GetColor("Danger") : GetColor("MutedText"));
    Bindings.Colors.Add("OxygenFill", bLowOxygen ? GetColor("Danger") : GetColor("Oxygen"));
    Bindings.Texts.Add("Ore", FString::Format("{}", Run->GetCarriedOre()));
    Bindings.Colors.Add("OreColor", Run->GetCarriedOre() > 0 ? GetColor("Ore")  : GetColor("Text"));
    Bindings.Texts.Add("Score", FString::Format("{}", Run->GetScore()));
    Bindings.Texts.Add("Time", FString::Format("{}:{:02}", Seconds / 60, Seconds % 60));
    Bindings.Colors.Add("TimeColor", Seconds <= 30 ? GetColor("Warning") : GetColor("MutedText"));
    Bindings.Flags.Add("Hit", Run->GetHitFlashTime() > 0.0f);
    FColor HitFlash = GetColor("HitFlash");
    HitFlash.A = static_cast<uint8>(static_cast<float>(HitFlash.A) * Run->GetHitFlashTime() / Run->GetSettings().HitFlashLength);
    Bindings.Colors.Add("HitFlash", HitFlash);

    // The message at the bottom, by what the ship does
    FString Message;
    FColor MessageColor = GetColor("Text");
    if (Run->GetBankFlashTime() > 0.0f)
    {
        Message = FString::Format("+{} ORE BANKED", Run->GetLastBankedOre());
        MessageColor = GetColor("Ok");
    }
    else if (Run->IsShipInBase())
    {
        Message = Run->GetOxygen() < Run->GetSettings().MaxOxygen ? "REFILLING OXYGEN" : "AT BASE";
        MessageColor = GetColor("Oxygen");
    }
    else if (Run->GetMiningTarget().IsSet())
    {
        Message = "MINING";
        MessageColor = GetColor("Ore");
    }
    else if (Run->GetRockInRange().IsSet())
    {
        Message = FString::Format("HOLD {} TO MINE", PlayerInput->GetActionKeys(PlayerInput->FindAction("Mine")).ToUpper());
    }
    Bindings.Texts.Add("Message", Message);
    Bindings.Colors.Add("MessageColor", MessageColor);
    Bindings.Flags.Add("HasMessage", !Message.IsEmpty());
    Screens.Hud->Draw(Painter, Bindings);

    DrawBaseArrow(Painter);
}

void MMoonMinerGame::DrawBaseArrow(SUIPainter& Painter) const
{
    // The base's place on the last frame's picture, in the painter's points
    const FVector2 Picture = Painter.GetSize();
    const float PointsPerPixel = Picture.X / FMath::Max(ShownPicture.X, 1.0f);
    const FVector2 BaseOnScreen = ShownCamera.PlaneToScreen(FVector2::Zero(), ShownPicture) * PointsPerPixel;
    const float Reach = Run->GetSettings().BaseRadius * ShownCamera.PixelsPerCentimeter * PointsPerPixel;
    if (BaseOnScreen.X > -Reach && BaseOnScreen.Y > -Reach && BaseOnScreen.X < Picture.X + Reach && BaseOnScreen.Y < Picture.Y + Reach)
    {
        return;
    }

    // Screen Y points down, so the screen angle uses -Y
    const float Scale = Screens.Hud->GetScale(Picture.Y);
    const FVector2 Half = Picture * 0.5f;
    const FVector2 Direction = (BaseOnScreen - Half).GetSafeNormal();
    const float EdgeX = (Half.X - ArrowInset * Scale) / FMath::Max(FMath::Abs(Direction.X), FMath::SmallNumber);
    const float EdgeY = (Half.Y - ArrowInset * Scale) / FMath::Max(FMath::Abs(Direction.Y), FMath::SmallNumber);
    const FVector2 ArrowCenter = Half + Direction * FMath::Min(EdgeX, EdgeY);
    const float ScreenAngle = FMath::Atan2(-Direction.Y, Direction.X);
    Painter.Image(Content->Arrow->GetUITextureId(), ArrowCenter, FVector2{ArrowSize, ArrowSize} * Scale, ScreenAngle, GetColor("Oxygen"));

    const int32 Meters = static_cast<int32>(Run->GetShip().Position.Length() / 100.0f);
    const FString Label = FString::Format("BASE {} m", Meters);
    const FUIFont Font = Screens.Hud->GetStyleFont("Small");
    const float FontSize = Screens.Hud->GetStyleFontSize("Small", Picture.Y);
    const FVector2 LabelSize = SUIPainter::MeasureText(Font, FontSize, Label);
    const FVector2 LabelCenter = ArrowCenter - Direction * (ArrowLabelGap * Scale);
    Painter.Text(Font, FontSize, {FMath::Floor(LabelCenter.X - LabelSize.X * 0.5f), FMath::Floor(LabelCenter.Y - LabelSize.Y * 0.5f)}, Label, GetColor("Oxygen"));
}

void MMoonMinerGame::DrawTitle(SUIPainter& Painter) const
{
    FWidgetBindings Bindings;
    FWidgetKeys::Add(Bindings, *PlayerInput);
    Screens.Title->Draw(Painter, Bindings);
}

void MMoonMinerGame::DrawGameOver(SUIPainter& Painter) const
{
    FWidgetBindings Bindings;
    const bool bOutOfOxygen = Run->GetEnd() == ERunEnd::OutOfOxygen;
    Bindings.Texts.Add("Reason", FString(bOutOfOxygen ? FStringView("OUT OF OXYGEN") : FStringView("TIME UP")));
    Bindings.Colors.Add("ReasonColor", bOutOfOxygen ? GetColor("Danger") : GetColor("Warning"));
    Bindings.Texts.Add("Banked", FString::Format("{}", Run->GetBankedOre()));
    Bindings.Texts.Add("Score", FString::Format("{}", Run->GetScore()));
    Bindings.Texts.Add("Best", FString::Format("{}", Records->GetBestScore()));
    Screens.GameOver->Draw(Painter, Bindings);
}

FColor MMoonMinerGame::GetColor(FStringView Name) const
{
    return Screens.Hud->GetStyleColor(FString::Format("Color.{}", Name));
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
