#include "Game/MMoonMinerGame.h"

#include "Application/MApplication.h"
#include "Audio/MAudio.h"
#include "Audio/MSoundPlayer.h"
#include "Autopilot/Library/FMiningAutopilot.h"
#include "Benchmark/MBenchmark.h"
#include "Components/Data/Components.h"
#include "Console/MConsole.h"
#include "Content/Library/FMoonMinerContents.h"
#include "Debug/MDebugDraw.h"
#include "GameUI/MWidgetScreen.h"
#include "Input/MInput.h"
#include "Look/MMoonMinerLook.h"
#include "Records/MMoonMinerRecords.h"
#include "Run/MMiningRun.h"
#include "Scenes/Library/FScene.h"
#include "UI/MUIContext.h"
#include "World/FScenePlane.h"

void MMoonMinerGame::OnStart(MApplication& Application)
{
    GameWorld = &Application.GetWorld();
    Prefabs = &Application.GetPrefabs();
    Audio = &Application.GetAudio();
    PlayerInput = &Application.GetInput();
    Benchmark = Application.GetBenchmark();
    if (const TResult<void> Loaded = LoadView(Application); Loaded.IsError())
    {
        FLog::Error(LogMoonMiner, "{}", Loaded.GetError().Message);
        Application.RequestExit(1);
        return;
    }
    SetUpPlayStart(Application);
    SetUpWorld(Application);

    const MCommandLine& CommandLine = Application.GetCommandLine();
    NextSeed = static_cast<uint64>(CommandLine.GetInt("Seed").Get(1));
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
#endif
    RegisterDebugTools(Application);
    RegisterCheats(Application);
    FLog::Info(LogMoonMiner, "Started. Press Enter to play, Escape to quit.");
}

void MMoonMinerGame::OnFixedUpdate(MApplication& Application, float)
{
    if (!Content.IsSet())
    {
        return;
    }

    // The world steps the run after this; here the game reacts to the last step and sets the controls
    if (!Run->IsActive())
    {
        EndRun(Application.GetInput());
    }

    // The title screen shows the field drifting by; the ship stays still. While playing, the ship reads the player's actions
    Run->SetPlayerControlled(State == EMoonMinerState::Playing);
    if (State == EMoonMinerState::Playing && bAutopilot)
    {
        Run->SetControls(FMiningAutopilot::Decide(*Run));
    }
}

void MMoonMinerGame::OnUpdate(MApplication& Application, float DeltaTime)
{
    MInput& Input = Application.GetInput();
    if (Input.WasActionPressed(QuitAction))
    {
        Application.RequestExit();
    }
    if (State != EMoonMinerState::Playing && Screens.Title.IsValid())
    {
        UpdateMenu(Application, Input);
    }
    FixedStepAlpha = Application.GetFixedStepAlpha();
    ElapsedTime += DeltaTime;
}

void MMoonMinerGame::OnShutdown(MApplication& Application)
{
    Application.GetConsole().UnregisterCommand(GiveOreCommand);
#if !ENGINE_BUILD_SHIPPING
    Application.GetUI().GetPanels().Unregister(DebugPanelId);
#endif
}

TResult<void> MMoonMinerGame::LoadView(MApplication& Application)
{
    // The startup scene's view names the camera, the framing and the HUD's assets
    bool bFoundView = false;
    GameWorld->Each<FMoonMinerViewComponent>([this, &bFoundView](MEntity, const FMoonMinerViewComponent& Found)
    {
        View = bFoundView ? View : Found;
        bFoundView = true;
    });
    if (!bFoundView)
    {
        return MakeError("The startup scene needs an entity with a Moon Miner View.");
    }
    TResult<FMoonMinerContent> Loaded = FMoonMinerContents::Load(Application, View);
    if (Loaded.IsError())
    {
        return Loaded.GetError();
    }
    Content = Loaded.StealValue();
    if (const TResult<void> ScreensReady = LoadScreens(Application); ScreensReady.IsError())
    {
        return ScreensReady.GetError();
    }
    return SetUpInput(Application);
}

TResult<void> MMoonMinerGame::LoadScreens(MApplication& Application)
{
    TUniquePtr<MWidgetScreen>* const Targets[] = {&Screens.Hud, &Screens.Title, &Screens.GameOver};
    const FAssetId Ids[] = {View.HudScreen, View.TitleScreen, View.GameOverScreen};
    for (int32 Index = 0; Index < GetArrayCount(Ids); ++Index)
    {
        TResult<TUniquePtr<MWidgetScreen>> Loaded = MWidgetScreen::Load(Application.GetRenderAssets(), Application.GetUI(), Ids[Index]);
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

void MMoonMinerGame::SetUpPlayStart(MApplication& Application)
{
    if (const TOptional<FVector>& Start = Application.GetPlayStart(); Start.IsSet())
    {
        const FVector2 Place = FScenePlane::Of(*GameWorld).ToPlane(Start.GetValue());
        const float Limit = FScene::GetSettings<FMiningRunSettings>(*GameWorld).WorldHalfSize - ShipStartMargin;
        ShipStart = FVector2{FMath::Clamp(Place.X, -Limit, Limit), FMath::Clamp(Place.Y, -Limit, Limit)};
    }
}

void MMoonMinerGame::SetUpWorld(MApplication& Application)
{
    // The rules and the look run on the application's world, which steps them
    Run = &MMiningRun::AddSubsystems(*GameWorld, *Prefabs);
    GameWorld->AddSubsystem<MMoonMinerLook>(ETickGroup::PostPhysics, Look);
    Look.Run = Run;
    Look.SpeedZoom = View.SpeedZoom;
    Records = GameWorld->GetSubsystem<MMoonMinerRecords>();
    if (Records == nullptr)
    {
        Records = &Application.GetSession().AddSubsystem<MMoonMinerRecords>(ETickGroup::PostPhysics, Application.GetSaveGames());
    }

    // Without a camera of its own in the scene, the game makes one
    const MEntity Camera = View.Camera.Resolve(*GameWorld);
    Look.Camera = Camera.IsValid() && Camera.Has<FCameraComponent>() ? Camera : GameWorld->CreateEntity("Camera");
    (void)Look.Camera.FindOrAdd<FCameraComponent>();
    (void)Look.Camera.FindOrAdd<FTransformComponent>();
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

void MMoonMinerGame::RegisterDebugTools(MApplication& Application)
{
#if !ENGINE_BUILD_SHIPPING
    Application.GetUI().GetPanels().Register({
        .Id = FString(DebugPanelId),
        .Title = "Moon Miner",
        .Group = "Moon Miner",
        .Icon = EUIIcon::Moon,
        .DefaultDock = EUIDock::Right,
        .bOpenByDefault = true,
        .Draw = [this]()
    { DrawDebugPanel(); },
    });

    // The console's show and the viewport's Show menu switch these with the engine's categories
    if (MDebugDraw* const Debug = GameWorld->GetSubsystem<MDebugDraw>())
    {
        Debug->AddCategory({.Name = FString(MMoonMinerLook::MiningRangeCategory), .Label = "Mining Range", .Group = "Moon Miner", .Color = FColor::FromHex(0xF2A27E)});
        Debug->AddCategory({.Name = FString(MMiningRun::DebrisHitsCategory), .Label = "Debris Hits", .Group = "Moon Miner", .Color = FColor::FromHex(0xE06C75)});
    }
#else
    (void)Application;
#endif
}

void MMoonMinerGame::RegisterCheats(MApplication& Application)
{
    Application.GetConsole().RegisterCommand({
        .Name = FString(GiveOreCommand),
        .Arguments = "<count>",
        .Description = "Put ore in the ship's hold",
        .bCheat = true,
        .Run = [this](MConsole& Console, TArrayView<const FString> Arguments)
    { GiveOre(Console, Arguments); },
    });
}

void MMoonMinerGame::GiveOre(MConsole& Console, TArrayView<const FString> Arguments)
{
    const TOptional<int64> Count = Arguments.IsEmpty() ? TOptional<int64>() : Arguments[0].View().ToInt64();
    if (!Count.IsSet() || Count.GetValue() <= 0 || !Run->IsActive())
    {
        Console.Print("give ore takes a count above 0, during a run.", EConsoleTone::Error);
        return;
    }
    Run->AddCarriedOre(static_cast<int32>(FMath::Min(Count.GetValue(), MaxGivenOre)));
    Console.Print(FString::Format("The hold has {} ore.", Run->GetCarriedOre()));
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
    const bool bPlaying = State == EMoonMinerState::Playing;
    Input.DeactivateContext(bPlaying ? MenuContext : FlightContext);
    (void)Input.ActivateContext(bPlaying ? FlightContext : MenuContext);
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

void MMoonMinerGame::StartRun(MInput& Input)
{
    ResetRun(NextSeed);
    ++NextSeed;
    SetState(Input, EMoonMinerState::Playing);
}

void MMoonMinerGame::EndRun(MInput& Input)
{
    if (State == EMoonMinerState::Playing && Benchmark != nullptr)
    {
        // A benchmark plays run after run until it has measured enough
        StartRun(Input);
    }
    else if (State == EMoonMinerState::Playing)
    {
        Records->AddScore(Run->GetScore());
        SetState(Input, EMoonMinerState::GameOver);
        FLog::Info(LogMoonMiner, "The run ended with a score of {}.", Run->GetScore());
    }
    else if (State == EMoonMinerState::Title)
    {
        ResetRun(NextSeed);
    }
}

void MMoonMinerGame::UpdateMenu(MApplication& Application, MInput& Input)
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
    if (!Input.WasActionPressed(StartAction) && Clicked.IsEmpty())
    {
        return;
    }
    if ((Clicked.IsEmpty() ? Menu.GetFocusedButton() : Clicked) == "Quit")
    {
        Application.RequestExit();
    }
    else
    {
        StartRun(Input);
    }
}

IMPLEMENT_GAME(MMoonMinerGame)
