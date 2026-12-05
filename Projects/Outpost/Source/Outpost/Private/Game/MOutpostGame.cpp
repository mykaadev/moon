#include "Game/MOutpostGame.h"

#include "Application/MApplication.h"
#include "Assets/MAssetManager.h"
#include "Benchmark/MBenchmark.h"
#include "Camera/MChaseCamera.h"
#include "Camera/MPhotoMode.h"
#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Delivery/MCargoDelivery.h"
#include "FOutpostTypes.h"
#include "Game/GameTypes.h"
#include "Hud/Data/FOutpostHudState.h"
#include "Hud/UI/SOutpostHud.h"
#include "Input/MInput.h"
#include "Physics3D/MPhysics3D.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rover/MRoverAutopilot.h"
#include "Rover/MRoverController.h"
#include "Scatter/MRockScatter.h"
#include "Setup/Library/FOutpostSetup.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIPainter.h"

void MOutpostGame::RegisterComponents(MComponentRegistry& Types)
{
    FOutpostTypes::Register(Types);
}

MOutpostGame::MOutpostGame() = default;

MOutpostGame::~MOutpostGame() = default;

void MOutpostGame::OnStart(MApplication& Application)
{
    GameWorld = &Application.GetWorld();
    ReadRockCount(Application);
    PlayerInput = &Application.GetInput();
    if (const TResult<void> Ready = SetUp(Application); Ready.IsError())
    {
        FLog::Error(LogOutpost, "{}", Ready.GetError().Message);
        Application.RequestExit(1);
        return;
    }
    bReady = true;

#if !ENGINE_BUILD_SHIPPING
    Application.GetUI().GetPanels().Register({
        .Id = "Outpost.Rover",
        .Title = "Outpost",
        .Group = "Outpost",
        .Icon = EUIIcon::Moon,
        .DefaultDock = EUIDock::Right,
        .bOpenByDefault = false,
        .Draw = [this]()
        {
            DrawDebugPanel();
        },
    });
    if (MDebugDraw* const Debug = GameWorld->GetSubsystem<MDebugDraw>())
    {
        Debug->AddCategory({.Name = FString(RouteCategory), .Label = "Autopilot Route", .Group = "Outpost", .Color = FColor::FromHex(0xF0AC46)});
    }
#endif
    FLog::Info(LogOutpost, "Started. Push the crates into the hangar bay; Escape quits.");
}

void MOutpostGame::ReadRockCount(MApplication& Application)
{
    const TOptional<int64> Rocks = Application.GetCommandLine().GetInt("Rocks");
    MRockScatter* const Scatter = GameWorld->GetSubsystem<MRockScatter>();
    if (!Rocks.IsSet() || Scatter == nullptr)
    {
        return;
    }
    if (Rocks.GetValue() < 0 || Rocks.GetValue() > 10000000)
    {
        FLog::Error(LogOutpost, "-Rocks needs a whole number from 0 to 10000000, for example -Rocks=50000. The scenes' counts stay.");
        return;
    }
    Scatter->SetTotalCount(static_cast<int32>(Rocks.GetValue()));
}

TResult<void> MOutpostGame::SetUp(MApplication& Application)
{
    // The project's game settings name everything else
    MPrefabLibrary& Prefabs = Application.GetPrefabs();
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
    TResult<TUniquePtr<SOutpostHud>> Loaded = SOutpostHud::Load(Application.GetAssets(), Application.GetUI(), Settings.Hud);
    if (Loaded.IsError())
    {
        return Loaded.GetError();
    }
    Hud = Loaded.StealValue();

    // The scene brings its colliders, gravity, cargo and delivery bay; the game adds the job that counts them
    MWorld& World = *GameWorld;
    Delivery = &World.AddSubsystem<MCargoDelivery>(ETickGroup::PostPhysics);

    // An editor's Play from Here starts the rover there; otherwise at the scene's player start
    Start = FOutpostSetup::FindStart(World, Settings);
    if (const TOptional<FVector>& PlayStart = Application.GetPlayStart(); PlayStart.IsSet())
    {
        Start.Location = PlayStart.GetValue();
    }
    else if (!World.Find(Settings.PlayerStartName).IsValid())
    {
        FLog::Warning(LogOutpost, "The scene has no entity named '{}', so the rover starts at the game settings' Fallback Start.", Settings.PlayerStartName);
    }
    TResult<MEntity> Placed = FOutpostSetup::PlaceRover(World, Prefabs, Settings.Rover, Start, Settings.StartLift);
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

    // -Crates=N drops a pile of crates beside the base, to load the physics
    const MCommandLine& CommandLine = Application.GetCommandLine();
    const TOptional<int64> Crates = CommandLine.GetInt("Crates");
    if (Crates.IsSet())
    {
        const TResult<int32> Dropped = FOutpostSetup::DropCrates(World, Prefabs, Settings, static_cast<int32>(FMath::Clamp(Crates.GetValue(), int64{0}, int64{Settings.MaxCrates})));
        if (Dropped.IsError())
        {
            return Dropped.GetError();
        }
        FLog::Info(LogOutpost, "Dropped {} crates.", Dropped.GetValue());
    }

    TResult<MEntity> Camera = FOutpostSetup::PlaceCamera(World, Prefabs, Settings.ChaseCamera);
    if (Camera.IsError())
    {
        return Camera.GetError();
    }
    Chase = Camera.GetValue().FindBehavior<MChaseCamera>();
    Photo = Camera.GetValue().FindBehavior<MPhotoMode>();
    if (Chase == nullptr || Photo == nullptr)
    {
        return MakeError("The chase camera prefab needs a Chase Camera and a Photo Mode on its root.");
    }
    Chase->Follow(Rover);
    Photo->SetEnabled(false);

    // The autopilot drives for automated runs, and always for a benchmark
    Benchmark = Application.GetBenchmark();
    bool bAutopilot = Benchmark != nullptr;
#if !ENGINE_BUILD_SHIPPING
    bAutopilot = bAutopilot || CommandLine.HasFlag("Autopilot");
#endif
    if (bAutopilot)
    {
        StartAutopilot();
    }
    if (Benchmark != nullptr)
    {
        Benchmark->AddNote("Crates", FString::Format("{}", Crates.IsSet() ? Crates.GetValue() : 0));
        Benchmark->AddNote("Waypoints", FString::Format("{}", Autopilot != nullptr ? Autopilot->GetWaypoints().Num() : 0));
    }
    return {};
}

TResult<void> MOutpostGame::SetUpInput(MApplication& Application)
{
    if (const TResult<void> Added = Application.AddInputActions(Settings.InputActions); Added.IsError())
    {
        return Added.GetError();
    }
    MInput& Input = Application.GetInput();
    QuitAction = Input.FindAction("Quit");
    PhotoModeAction = Input.FindAction("PhotoMode");
    ResetAction = Input.FindAction("Reset");
    for (const FStringView Name : {"Quit", "PhotoMode", "Reset", "Throttle", "Steer", "Handbrake", "Fly", "Lift", "Look", "Fast"})
    {
        if (!Input.FindAction(Name).IsValid())
        {
            return MakeError("The input actions of Outpost need Quit, PhotoMode, Reset, Throttle, Steer, Handbrake, Fly, Lift, Look and Fast; '{}' is missing.", Name);
        }
    }
    (void)Input.ActivateContext(GameContext);
    (void)Input.ActivateContext(DriveContext);
    return {};
}

void MOutpostGame::StartAutopilot()
{
    const TArray<FVector> Route = FOutpostSetup::ReadRoute(*GameWorld);
    if (Route.IsEmpty())
    {
        FLog::Warning(LogOutpost, "The scene has no Autopilot Route with points, so the rover stands still. Add one, and its points, in the editor.");
    }
    Autopilot = &Rover.AddBehavior<MRoverAutopilot>();
    Autopilot->FollowRoute(Route, true);
}

void MOutpostGame::OnFixedUpdate(MApplication& Application, float FixedDeltaTime)
{
    (void)Application;
    (void)FixedDeltaTime;
    if (!bReady)
    {
        return;
    }

    // A rover that fell out of the world goes back to where it started
    FTransformComponent& Transform = Rover.Edit<FTransformComponent>();
    if (Transform.Local.Location.Z < FallLimit)
    {
        Transform.Local.Location = Start.Location;
        Transform.Local.Rotation = Start.Rotation;
        Controller->RequestReset();
    }

#if !ENGINE_BUILD_SHIPPING
    // The route the autopilot drives, when its debug category is on
    MDebugDraw* const Debug = GameWorld->GetSubsystem<MDebugDraw>();
    if (Autopilot != nullptr && Debug != nullptr && Debug->IsShown(RouteCategory))
    {
        const TArrayView<const FVector> Route = Autopilot->GetWaypoints();
        for (int32 Index = 0; Index < Route.Num(); ++Index)
        {
            const FVector Lift = FVector::Up() * 50.0f;
            Debug->Line3D(RouteCategory, Route[Index] + Lift, Route[(Index + 1) % Route.Num()] + Lift);
        }
    }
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
    // In photo mode the camera flies and the rover rolls on by itself, or as the autopilot drives it
    bPhotoMode = !bPhotoMode;
    Chase->SetEnabled(!bPhotoMode);
    Photo->SetEnabled(bPhotoMode);
    if (bPhotoMode)
    {
        Input.DeactivateContext(DriveContext);
        (void)Input.ActivateContext(PhotoContext);
    }
    else
    {
        Input.DeactivateContext(PhotoContext);
        (void)Input.ActivateContext(DriveContext);
    }
    if (Autopilot == nullptr)
    {
        Controller->SetControls({});
        Controller->SetReadsInput(!bPhotoMode);
    }
}

void MOutpostGame::OnDrawUI(SUIPainter& Painter)
{
    if (!bReady)
    {
        return;
    }
    Hud->Draw(Painter, MakeHudState(Painter.GetSize()), *PlayerInput);
}

FOutpostHudState MOutpostGame::MakeHudState(FVector2 PictureSize) const
{
    FOutpostHudState State;
    const FVector Location = Rover.ComputeWorldTransform().Location;
    const FVector Base = GameWorld->FromUniverse(FDoubleVector{});
    const auto BearingTo = [Location](const FVector& Target)
    {
        return FMath::RadiansToDegrees(FMath::Atan2(Target.Y - Location.Y, Target.X - Location.X));
    };
    const FVector ToBase{Base.X - Location.X, Base.Y - Location.Y, 0.0f};
    State.SpeedKilometersPerHour = Controller->GetForwardSpeed() * 0.036f;
    State.BaseDistanceMeters = ToBase.Length() / 100.0f;
    State.BaseBearing = BearingTo(Base);
    const FCameraView View = MakeView();
    State.Heading = FMath::RadiansToDegrees(FMath::Atan2(View.Forward.Y, View.Forward.X));

    // The nearest bay, on the compass and over the picture
    float Nearest = 0.0f;
    for (const MEntity Bay : Delivery->GetBays())
    {
        const FVector BayLocation = Bay.ComputeWorldTransform().Location;
        const float Distance = (BayLocation - Location).Length();
        if (State.BayBearing.IsSet() && Distance >= Nearest)
        {
            continue;
        }
        Nearest = Distance;
        State.BayBearing = BearingTo(BayLocation);
        State.BayDistanceMeters = Distance / 100.0f;
        const FCameraPoint OnPicture = View.Project(BayLocation, PictureSize);
        State.BayOnScreen = OnPicture.Depth > 0.0f ? TOptional<FVector2>(OnPicture.Screen) : TOptional<FVector2>();
    }

    State.Delivered = Delivery->GetDeliveredCount();
    State.CargoCount = Delivery->GetCargoCount();
    State.ElapsedTime = Delivery->GetElapsedTime();
    State.bComplete = Delivery->IsComplete();
    State.bJustDelivered = Delivery->GetTimeSinceDelivery() < Settings.DeliveryMessageTime;
    State.bShowHints = RunTime < Settings.HintTime;
    State.bPhotoMode = bPhotoMode;
    State.bAutopilot = Autopilot != nullptr;
    return State;
}

FCameraView MOutpostGame::MakeView() const
{
    // The renderer keeps only its 2D view, so the 3D one is made again from the camera it draws through
    const MEntity Camera = GameWorld->FindViewCamera();
    if (!Camera.IsValid())
    {
        return FCameraView{};
    }
    const FQuat Rotation = Camera.Get<FTransformComponent>().World.Rotation;
    const float HalfAngle = FMath::DegreesToRadians(FMath::Clamp(Camera.Get<FCameraComponent>().FieldOfView, 1.0f, 179.0f)) * 0.5f;
    return FCameraView::Perspective(Camera.Get<FTransformComponent>().World.Location, Rotation.RotateVector(FVector::Forward()), Rotation.RotateVector(FVector::Right()), Rotation.RotateVector(FVector::Up()), 0.5f * FMath::Cos(HalfAngle) / FMath::Sin(HalfAngle));
}

void MOutpostGame::OnShutdown(MApplication& Application)
{
#if !ENGINE_BUILD_SHIPPING
    Application.GetUI().GetPanels().Unregister("Outpost.Rover");
#else
    (void)Application;
#endif
}

#if !ENGINE_BUILD_SHIPPING
void MOutpostGame::DrawDebugPanel() const
{
    if (!SUI::BeginProperties("Rover"))
    {
        return;
    }
    const FTransform Placed = Rover.ComputeWorldTransform();
    const FRoverControls& Controls = Controller->GetControls();
    SUI::Property("Location");
    SUI::TextMono(FString::Format("{:.0f}, {:.0f}, {:.0f} cm", Placed.Location.X, Placed.Location.Y, Placed.Location.Z));
    SUI::Property("Speed");
    SUI::Text(FString::Format("{:.0f} cm/s", Controller->GetForwardSpeed()));
    SUI::Property("Throttle, steer");
    SUI::Text(FString::Format("{:.2f}, {:.2f}{}", Controls.Throttle, Controls.Steer, Controls.bHandbrake ? ", handbrake" : ""));
    SUI::Property("Autopilot");
    SUI::Text(Autopilot != nullptr ? FString::Format("waypoint {} of {}, lap {}, {} back-outs", Autopilot->GetNextWaypoint() + 1, Autopilot->GetWaypoints().Num(), Autopilot->GetLapCount() + 1, Autopilot->GetBackOutCount()) : FString("off"));
    SUI::Property("Cargo delivered");
    SUI::Text(FString::Format("{} / {}", Delivery->GetDeliveredCount(), Delivery->GetCargoCount()));
    if (const MPhysics3D* const Physics = GameWorld->GetSubsystem<MPhysics3D>())
    {
        SUI::Property("Bodies");
        SUI::Text(FString::Format("{}", Physics->GetBodyCount()));
    }
    SUI::EndProperties();
}
#endif

IMPLEMENT_GAME(MOutpostGame)
