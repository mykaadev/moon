#include "Game/MOutpostGame.h"

#include "Application/MApplication.h"
#include "Benchmark/MBenchmark.h"
#include "Camera/MChaseCamera.h"
#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Delivery/MCargoDelivery.h"
#include "Game/GameTypes.h"
#include "Hud/UI/SOutpostHud.h"
#include "Input/MFreeCamera.h"
#include "Input/MInput.h"
#include "Rover/MRoverAutopilot.h"
#include "Rover/MRoverController.h"
#include "Setup/Library/FOutpostSetup.h"
#include "UI/MUIContext.h"

MOutpostGame::MOutpostGame() = default;

MOutpostGame::~MOutpostGame() = default;

void MOutpostGame::OnStart(MApplication& Application)
{
    GameWorld = &Application.GetWorld();
    PlayerInput = &Application.GetInput();
    if (const TResult<void> Ready = SetUp(Application); Ready.IsError())
    {
        FLog::Error(LogOutpost, "{}", Ready.GetError().Message);
        Application.RequestExit(1);
        return;
    }
    bReady = true;
#if !ENGINE_BUILD_SHIPPING
    RegisterDebugTools(Application);
#endif
    FLog::Info(LogOutpost, "Started. Push the crates into the hangar bay; Escape quits.");
}

TResult<void> MOutpostGame::SetUp(MApplication& Application)
{
    // The project's game settings name everything else
    TResult<FOutpostGameSettings> Read = Application.ReadGameSettings<FOutpostGameSettings>();
    if (Read.IsError())
    {
        return MakeError("{} Name the Outpost game settings file in Project Settings.", Read.GetError().Message);
    }
    Settings = Read.StealValue();
    if (const TResult<void> InputReady = SetUpInput(Application); InputReady.IsError())
    {
        return InputReady.GetError();
    }
    TResult<TUniquePtr<SOutpostHud>> Loaded =
        SOutpostHud::Load(Application.GetRenderAssets(), Application.GetUI(), Settings.Hud);
    if (Loaded.IsError())
    {
        return Loaded.GetError();
    }
    Hud = Loaded.StealValue();

    // The scene brings its colliders, gravity, cargo and delivery bay; the game adds the job that counts them
    Delivery = &GameWorld->AddSubsystem<MCargoDelivery>(ETickGroup::PostPhysics);
    if (const TResult<void> Placed = PlaceRover(Application); Placed.IsError())
    {
        return Placed.GetError();
    }
    const TResult<int32> Dropped = DropCrates(Application);
    if (Dropped.IsError())
    {
        return Dropped.GetError();
    }
    if (const TResult<void> Placed = PlaceCamera(Application); Placed.IsError())
    {
        return Placed.GetError();
    }
    SetUpAutopilot(Application, Dropped.GetValue());
    return {};
}

TResult<void> MOutpostGame::SetUpInput(MApplication& Application)
{
    if (const TResult<void> Added = Application.AddInputActions(Settings.InputActions); Added.IsError())
    {
        return Added.GetError();
    }
    MInput& Input = Application.GetInput();
    if (const TResult<void> Required = Input.RequireActions(RequiredActions); Required.IsError())
    {
        return Required.GetError();
    }
    QuitAction = Input.FindAction("Quit");
    PhotoModeAction = Input.FindAction("PhotoMode");
    ResetAction = Input.FindAction("Reset");
    Input.ActivateContext(GameContext);
    Input.ActivateContext(DriveContext);
    return {};
}

TResult<void> MOutpostGame::PlaceRover(MApplication& Application)
{
    // An editor's Play from Here starts the rover there; otherwise at the scene's player start
    Start = FOutpostSetup::FindStart(*GameWorld, Settings);
    if (const TOptional<FVector>& PlayStart = Application.GetPlayStart(); PlayStart.IsSet())
    {
        Start.Location = PlayStart.GetValue();
    }
    else if (!GameWorld->Find(Settings.PlayerStartName).IsValid())
    {
        FLog::Warning(LogOutpost, "The scene has no entity named '{}', so the rover starts at the game settings' "
                                  "Fallback Start.",
            Settings.PlayerStartName);
    }
    class MPrefabLibrary& Prefabs = Application.GetPrefabs();
    TResult<MEntity> Placed = FOutpostSetup::PlaceRover(*GameWorld, Prefabs, Settings.Rover, Start, Settings.StartLift);
    if (Placed.IsError())
    {
        return Placed.GetError();
    }
    Rover = Placed.GetValue();
    Controller = Rover.FindBehavior<MRoverController>();
    if (Controller == nullptr)
    {
        return MakeError("The rover prefab has no Rover Controller on its root. Add one in the prefab editor.");
    }
    return {};
}

TResult<int32> MOutpostGame::DropCrates(MApplication& Application)
{
    // -Crates=N drops a pile of crates beside the base, to load the physics
    const TOptional<int64> Crates = Application.GetCommandLine().GetInt("Crates");
    if (!Crates.IsSet())
    {
        return 0;
    }
    const int32 Count = static_cast<int32>(FMath::Clamp(Crates.GetValue(), int64{0}, int64{Settings.MaxCrates}));
    TResult<int32> Dropped = FOutpostSetup::DropCrates(*GameWorld, Application.GetPrefabs(), Settings, Count);
    if (Dropped.IsOk())
    {
        FLog::Info(LogOutpost, "Dropped {} crates.", Dropped.GetValue());
    }
    return Dropped;
}

TResult<void> MOutpostGame::PlaceCamera(MApplication& Application)
{
    TResult<MEntity> Camera = FOutpostSetup::PlaceCamera(*GameWorld, Application.GetPrefabs(), Settings.ChaseCamera);
    if (Camera.IsError())
    {
        return Camera.GetError();
    }
    Chase = Camera.GetValue().FindBehavior<MChaseCamera>();
    FreeCamera = Camera.GetValue().FindBehavior<MFreeCamera>();
    if (Chase == nullptr || FreeCamera == nullptr)
    {
        return MakeError("The chase camera prefab needs a Chase Camera and a Free Camera on its root.");
    }
    Chase->Follow(Rover);
    FreeCamera->SetEnabled(false);
    return {};
}

void MOutpostGame::SetUpAutopilot(MApplication& Application, int32 CrateCount)
{
    // The autopilot drives for automated runs, and always for a benchmark
    MBenchmark* const Benchmark = Application.GetBenchmark();
    bool bAutopilot = Benchmark != nullptr;
#if !ENGINE_BUILD_SHIPPING
    bAutopilot = bAutopilot || Application.GetCommandLine().HasFlag("Autopilot");
#endif
    if (bAutopilot)
    {
        const TArray<FVector> Route = FOutpostSetup::ReadRoute(*GameWorld);
        if (Route.IsEmpty())
        {
            FLog::Warning(LogOutpost, "The scene has no Autopilot Route with points, so the rover stands still. "
                                      "Add one, and its points, in the editor.");
        }
        Autopilot = &Rover.AddBehavior<MRoverAutopilot>();
        Autopilot->FollowRoute(Route, true);
    }
    if (Benchmark != nullptr)
    {
        Benchmark->AddNote("Crates", FString::Format("{}", CrateCount));
        const int32 Waypoints = Autopilot != nullptr ? Autopilot->GetWaypoints().Num() : 0;
        Benchmark->AddNote("Waypoints", FString::Format("{}", Waypoints));
    }
}

void MOutpostGame::OnFixedUpdate(MApplication&, float)
{
    if (!bReady)
    {
        return;
    }

    // A rover that fell out of the world goes back to where it started
    if (Rover.Get<FTransformComponent>().Local.Location.Z < FallLimit)
    {
        FTransformComponent& Transform = Rover.Edit<FTransformComponent>();
        Transform.Local.Location = Start.Location;
        Transform.Local.Rotation = Start.Rotation;
        Controller->RequestReset();
    }
#if !ENGINE_BUILD_SHIPPING
    DrawRoute();
#endif
}

void MOutpostGame::OnUpdate(MApplication& Application, float DeltaTime)
{
    RunTime += DeltaTime;
    MInput& Input = Application.GetInput();
    if (Input.WasActionPressed(QuitAction))
    {
        Application.RequestExit();
    }
    if (!bReady)
    {
        return;
    }
    if (Input.WasActionPressed(PhotoModeAction))
    {
        TogglePhotoMode(Input);
    }

    // Pressed in a frame, which may hold no fixed step, so the controller takes it at the next one
    if (Input.WasActionPressed(ResetAction) && !bPhotoMode)
    {
        Controller->RequestReset();
    }
}

void MOutpostGame::TogglePhotoMode(MInput& Input)
{
    // In photo mode the camera flies, with its own controls, and the rover rolls on by itself, or as the autopilot
    // drives it
    bPhotoMode = !bPhotoMode;
    Chase->SetEnabled(!bPhotoMode);
    FreeCamera->SetEnabled(bPhotoMode);
    if (bPhotoMode)
    {
        Input.DeactivateContext(DriveContext);
    }
    else
    {
        Input.ActivateContext(DriveContext);
    }
    if (Autopilot == nullptr)
    {
        Controller->SetControls({});
        Controller->SetReadsInput(!bPhotoMode);
    }
}

void MOutpostGame::OnShutdown(MApplication& Application)
{
#if !ENGINE_BUILD_SHIPPING
    Application.GetUI().GetPanels().Unregister(PanelId);
#else
    (void)Application;
#endif
}

#if !ENGINE_BUILD_SHIPPING
void MOutpostGame::RegisterDebugTools(MApplication& Application)
{
    const auto DrawPanel = [this]()
    {
        DrawDebugPanel();
    };
    Application.GetUI().GetPanels().Register({
        .Id = FString(PanelId),
        .Title = "Outpost",
        .Group = "Outpost",
        .Icon = EUIIcon::Moon,
        .DefaultDock = EUIDock::Right,
        .bOpenByDefault = false,
        .Draw = DrawPanel,
    });
    if (MDebugDraw* const Debug = GameWorld->GetSubsystem<MDebugDraw>())
    {
        Debug->AddCategory({
            .Name = FString(RouteCategory),
            .Label = "Autopilot Route",
            .Group = "Outpost",
            .Color = FColor::FromHex(0xF0AC46),
        });
    }
}
#endif

IMPLEMENT_GAME(MOutpostGame)
