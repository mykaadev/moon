#include "Game/MSandboxGame.h"

#include "Assets/MAssetRegistry.h"
#include "Benchmark/MBenchmark.h"
#include "Benchmarks/MSceneBenchmarkRun.h"
#include "Components/Data/Components.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Input/MInput.h"
#include "Misc/Library/FSystem.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Rendering/MRenderer.h"
#include "SceneMenu/Library/FSandboxSceneList.h"
#include "SceneMenu/UI/SSandboxSceneMenu.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogSandbox{"Sandbox"};

void MSandboxGame::OnStart(MApplication& Application)
{
    SceneMenu = MakeUnique<SSandboxSceneMenu>(Application.GetUI());
    CrateMesh = FAssetId::Parse(CrateMeshId).GetValue();
    PillarMesh = FAssetId::Parse(PillarMeshId).GetValue();
    SpheresMesh = FAssetId::Parse(SpheresMeshId).GetValue();
    if (const TResult<void> InputReady = SetUpInput(Application); InputReady.IsError())
    {
        FLog::Error(LogSandbox, "{}", InputReady.GetError().Message);
        Application.RequestExit(1);
        return;
    }

#if !ENGINE_BUILD_SHIPPING
    const auto DrawPanel = [this]()
    {
        DrawDebugPanel();
    };
    Application.GetUI().GetPanels().Register({
        .Id = FString(PanelId),
        .Title = "Sandbox",
        .Group = "Sandbox",
        .Icon = EUIIcon::Entity,
        .DefaultDock = EUIDock::Right,
        .bOpenByDefault = true,
        .Draw = DrawPanel,
    });
#endif

    SetUpScenes(Application);
}

void MSandboxGame::SetUpScenes(MApplication& Application)
{
    Scenes = FSandboxSceneList::Find(Application.GetAssetRegistry());
    CurrentScene = Scenes.IndexOfByPredicate(
        [StartupScene = Application.GetStartupScene()](const FSandboxScene& Scene)
    {
        return Scene.Id == StartupScene;
    });

    // -Open picks a scene by its path, in place of the startup scene
    const TOptional<FString> Open = Application.GetCommandLine().GetValue("Open");
    const int32 Opened = Open.IsSet() ? FSandboxSceneList::FindByPath(Scenes, Open.GetValue()) : IndexNone;
    if (Open.IsSet() && Opened == IndexNone)
    {
        FLog::Error(LogSandbox, "-Open names no scene: '{}'. Write it Feature/Name, as Shadows/CutoutShadow.", Open.GetValue());
        Application.RequestExit(1);
        return;
    }
    if (Opened != IndexNone)
    {
        OpenScene(Application, Opened);
    }
    else
    {
        StartScene(Application);
    }
    if (Application.GetCommandLine().HasFlag("BenchmarkScenes"))
    {
        StartSceneBenchmarks(Application);
    }
    if (Application.GetCommandLine().HasFlag("SceneMenu"))
    {
        SceneMenu->Toggle(CurrentScene);
    }
    FLog::Info(LogSandbox, "Tab opens the scene menu: {} scenes.", Scenes.Num());
}

void MSandboxGame::StartSceneBenchmarks(MApplication& Application)
{
    const MCommandLine& CommandLine = Application.GetCommandLine();
    const int64 Seconds = CommandLine.GetInt("BenchmarkScenes").Get(DefaultBenchmarkSeconds);
    const FString Only = CommandLine.GetValue("Only").Get(FString());
    TArray<FSandboxScene> Measured;
    for (const FSandboxScene& Scene : Scenes)
    {
        if (FSandboxSceneList::GetPath(Scene).View().Contains(Only, ECaseSensitivity::Insensitive))
        {
            Measured.Add(Scene);
        }
    }

    // The reports go beside the project's content, in a folder named after the time
    const FLocalTime Now = FSystem::ToLocalTime(FSystem::GetUnixSeconds());
    const FString Stamp = FString::Format(
        "{:04}-{:02}-{:02} {:02}-{:02}-{:02}", Now.Year, Now.Month, Now.Day, Now.Hour, Now.Minute, Now.Second);
    const FString Folder = FPath::Normalize(
        FPath::Combine(Application.GetAssetRegistry().GetContentDirectory(), FString::Format("../Saved/Benchmarks/{}", Stamp)));
    if (const TResult<void> Made = FFileSystem::CreateDirectories(Folder); Made.IsError())
    {
        FLog::Error(LogSandbox, "The benchmark folder cannot be made: {}", Made.GetError().Message);
        Application.RequestExit(1);
        return;
    }
    const FString Program =
        FPath::Combine(FPlatformPaths::GetExecutableDirectory(), FPlatformPaths::GetExecutableFileName(Application.GetTitle()));
    FLog::Info(LogSandbox, "Measuring {} scenes for {} seconds each, into '{}'.", Measured.Num(), Seconds, Folder);
    BenchmarkRun = MakeUnique<MSceneBenchmarkRun>(
        Program, MoveTemp(Measured), static_cast<float>(Seconds), Folder, CommandLine.GetValue("Compare").Get(FString()));

    // This program only waits on the scenes' programs: an empty world leaves the machine to them
    StressMeshes.Clear();
    Application.ResetWorld();
    bSceneMode = true;
}

void MSandboxGame::OpenScene(MApplication& Application, int32 Index)
{
    // The stress meshes go with the world they were placed in
    StressMeshes.Clear();
    ChurnFrames = 240;
    ChurnCursor = 0;
    MovingSeconds = 0.0f;
    Application.ResetWorld();
    if (const TResult<int32> Loaded = Application.LoadScene(Scenes[Index].Id); Loaded.IsError())
    {
        FLog::Error(LogSandbox, "The scene {} cannot load: {}", FSandboxSceneList::GetPath(Scenes[Index]),
            Loaded.GetError().Message);
    }
    CurrentScene = Index;
    StartScene(Application);
}

void MSandboxGame::StartScene(MApplication& Application)
{
    // A scene with a camera is flown through by the camera's Free Camera; otherwise the square shows
    bSceneMode = Application.GetWorld().FindViewCamera().IsValid();
    if (MBenchmark* const Benchmark = Application.GetBenchmark(); Benchmark && Scenes.IsValidIndex(CurrentScene))
    {
        Benchmark->AddNote("Scene", FSandboxSceneList::GetPath(Scenes[CurrentScene]));
    }
    MInput& Input = Application.GetInput();
    if (bSceneMode)
    {
        Input.DeactivateContext(SquareContext);
        PlaceStressMeshes(Application);
        FLog::Info(LogSandbox, "The camera's Free Camera flies it, and Escape quits.");
        return;
    }
    Input.ActivateContext(SquareContext);

    MRenderer& Renderer = Application.GetRenderer();
    Renderer.SetClearColor(BackgroundColor);
    Position = (Renderer.GetOutputSize() - SquareSize) * 0.5f;
    PreviousPosition = Position;

#if !ENGINE_BUILD_SHIPPING
    // The developer overlay shows at once, with the square's panel
    Application.GetUI().SetPanelsVisible(true);
#endif

    FLog::Info(LogSandbox,
        "Arrow keys or WASD move, Space changes color, F1 shows or hides the developer overlay, and Escape quits.");
}

TResult<void> MSandboxGame::SetUpInput(MApplication& Application)
{
    const TResult<void> Added = Application.AddInputActions(FAssetId::Parse(InputActionsId).GetValue());
    if (Added.IsError())
    {
        return Added.GetError();
    }
    MInput& Input = Application.GetInput();
    if (const TResult<void> Required = Input.RequireActions(RequiredActions); Required.IsError())
    {
        return Required.GetError();
    }
    QuitAction = Input.FindAction("Quit");
    MoveAction = Input.FindAction("SquareMove");
    ColorAction = Input.FindAction("SquareColor");
    SceneMenuAction = Input.FindAction("SceneMenu");
    SceneMenuOpenAction = Input.FindAction("SceneMenuOpen");
    SceneMenuUpAction = Input.FindAction("SceneMenuUp");
    SceneMenuDownAction = Input.FindAction("SceneMenuDown");
    Input.ActivateContext(GameContext);
    return {};
}

void MSandboxGame::OnFixedUpdate(MApplication& Application, float FixedDeltaTime)
{
    if (bSceneMode)
    {
        MoveStressMeshes(FixedDeltaTime);
        return;
    }
    MoveSquare(Application, FixedDeltaTime);
}

void MSandboxGame::MoveSquare(MApplication& Application, float FixedDeltaTime)
{
    // Screen Y points down, so "up" is negative Y
    const FVector2 Move = Application.GetInput().GetAxis2D(MoveAction);
    const FVector2 Direction{Move.X, -Move.Y};

    // A diagonal moves as fast as a straight line; a stick pushed part of the way moves slower
    PreviousPosition = Position;
    Position += (Direction.Length() > 1.0f ? Direction.GetSafeNormal() : Direction) * Speed * FixedDeltaTime;

    const FVector2 MaxPosition = Application.GetRenderer().GetOutputSize() - SquareSize;
    Position.X = FMath::Clamp(Position.X, 0.0f, FMath::Max(MaxPosition.X, 0.0f));
    Position.Y = FMath::Clamp(Position.Y, 0.0f, FMath::Max(MaxPosition.Y, 0.0f));
}

void MSandboxGame::OnUpdate(MApplication& Application, float)
{
    const MInput& Input = Application.GetInput();
    if (Input.WasActionPressed(QuitAction))
    {
        Application.RequestExit();
        return;
    }
    if (BenchmarkRun.IsValid())
    {
        if (BenchmarkRun->Update())
        {
            Application.RequestExit(BenchmarkRun->Finish() ? 0 : 1);
        }
        FSystem::Sleep(BenchmarkWaitSeconds);
        return;
    }
    UpdateSceneMenu(Application);
    if (bSceneMode)
    {
        ChurnStressMeshes(Application.GetWorld());
        return;
    }
    if (Input.WasActionPressed(ColorAction))
    {
        bUseAlternateColor = !bUseAlternateColor;
    }

    FixedStepAlpha = Application.GetFixedStepAlpha();
}

void MSandboxGame::OnRender(MRenderer& Renderer)
{
    if (bSceneMode)
    {
        return;
    }
    const FVector2 DrawPosition = PreviousPosition + (Position - PreviousPosition) * FixedStepAlpha;
    Renderer.FillRect(DrawPosition, SquareSize, bUseAlternateColor ? AlternateColor : SquareColor);
}

void MSandboxGame::UpdateSceneMenu(MApplication& Application)
{
    MInput& Input = Application.GetInput();
    if (Input.WasActionPressed(SceneMenuAction))
    {
        SceneMenu->Toggle(CurrentScene);
    }
    if (Input.WasActionPressed(SceneMenuUpAction))
    {
        SceneMenu->MoveFocus(-1, Scenes.Num());
    }
    if (Input.WasActionPressed(SceneMenuDownAction))
    {
        SceneMenu->MoveFocus(1, Scenes.Num());
    }
    if (Input.WasActionPressed(SceneMenuOpenAction))
    {
        SceneMenu->PickFocused();
    }

    if (const int32 Picked = SceneMenu->TakePicked(); Picked != IndexNone)
    {
        OpenScene(Application, Picked);
    }

    // The menu's keys hide the camera's and the square's while it shows
    if (SceneMenu->IsOpen() && !Input.IsContextActive(SceneMenuContext))
    {
        Input.ActivateContext(SceneMenuContext);
    }
    else if (!SceneMenu->IsOpen() && Input.IsContextActive(SceneMenuContext))
    {
        Input.DeactivateContext(SceneMenuContext);
    }
}

void MSandboxGame::OnDrawUI(SUIPainter& Painter, const TOptional<FCameraView>&)
{
    SceneMenu->Draw(Painter, Scenes, CurrentScene);
}

void MSandboxGame::OnShutdown(MApplication& Application)
{
#if !ENGINE_BUILD_SHIPPING
    Application.GetUI().GetPanels().Unregister(PanelId);
#else
    (void)Application;
#endif
}

void MSandboxGame::PlaceStressMeshes(MApplication& Application)
{
    const MCommandLine& CommandLine = Application.GetCommandLine();
    const int64 Crates = FMath::Clamp<int64>(CommandLine.GetInt("Crates").Get(0), 0, MaxStressCount);
    StressSpheres = FMath::Clamp<int64>(CommandLine.GetInt("Spheres").Get(0), 0, MaxStressCount);
    MovingMeshes = FMath::Clamp<int64>(CommandLine.GetInt("Moving").Get(0), 0, MaxStressCount);
    ChurnedMeshes = FMath::Clamp<int64>(CommandLine.GetInt("Churn").Get(0), 0, MaxStressCount);
    const int64 Total = Crates + StressSpheres;
    MWorld& World = Application.GetWorld();
    for (int64 Index = 0; Index < Total; ++Index)
    {
        StressMeshes.Add(PlaceStressMesh(World, Index, Total, StressSpheres));
    }
    // A crate stretched into a wall between the camera and the field
    if (CommandLine.HasFlag("Wall"))
    {
        MEntity Wall = World.CreateEntity("Wall");
        Wall.Add<FTransformComponent>().Local = {
            .Location = {-400.0f, 0.0f, 0.0f},
            .Rotation = FQuat::Identity(),
            .Scale = {0.2f, 20.0f, 12.0f},
        };
        Wall.Add<FStaticMeshComponent>({.Mesh = CrateMesh});
    }
    if (Total > 0)
    {
        FLog::Info(LogSandbox, "Placed {} crates and pillars and {} spheres; {} move, {} churn.", Crates, StressSpheres,
            FMath::Min(MovingMeshes, Total), FMath::Min(ChurnedMeshes, Total));
    }
}

void MSandboxGame::MoveStressMeshes(float FixedDeltaTime)
{
    // Each moving mesh bobs a meter up and down, out of step with its neighbors; they are spread
    // evenly over the field
    MovingSeconds += FixedDeltaTime;
    const int64 Moving = FMath::Min<int64>(MovingMeshes, StressMeshes.Num());
    const int64 Stride = Moving > 0 ? StressMeshes.Num() / Moving : 1;
    for (int64 Index = 0; Index < Moving; ++Index)
    {
        const float Height = 100.0f * FMath::Sin(MovingSeconds * 2.0f + static_cast<float>(Index));
        StressMeshes[Index * Stride].Edit<FTransformComponent>().Local.Location.Z = Height;
    }
}

void MSandboxGame::ChurnStressMeshes(MWorld& World)
{
    // Churned meshes leave and come back as new entities, which take other slots in the renderer
    if (ChurnedMeshes <= 0 || ChurnFrames <= 0 || StressMeshes.IsEmpty())
    {
        return;
    }
    --ChurnFrames;
    for (int64 Churned = 0; Churned < ChurnedMeshes; ++Churned)
    {
        const int64 Index = (ChurnCursor * 7919) % StressMeshes.Num();
        ++ChurnCursor;
        StressMeshes[Index].Destroy();
        StressMeshes[Index] = PlaceStressMesh(World, Index, StressMeshes.Num(), StressSpheres);
    }
}

MEntity MSandboxGame::PlaceStressMesh(MWorld& World, int64 Index, int64 Total, int64 Spheres) const
{
    // A square grid ahead of the camera, the spheres spread evenly through it
    const int64 Side = static_cast<int64>(FMath::Ceil(FMath::Sqrt(static_cast<float>(Total))));
    const float Spacing = StressArea / static_cast<float>(Side);
    const bool bSphere = (Index * Spheres) / Total != ((Index + 1) * Spheres) / Total;
    const FAssetId Mesh = bSphere ? SpheresMesh : (Index % 2 == 0 ? CrateMesh : PillarMesh);
    MEntity Placed = World.CreateEntity("Stress");
    const float Row = static_cast<float>(Index / Side);
    const float Column = static_cast<float>(Index % Side) - static_cast<float>(Side) * 0.5f;
    Placed.Add<FTransformComponent>().Local.Location = {Row * Spacing, Column * Spacing, 0.0f};
    Placed.Add<FStaticMeshComponent>({.Mesh = Mesh});
    return Placed;
}

#if !ENGINE_BUILD_SHIPPING
void MSandboxGame::DrawDebugPanel()
{
    if (!SUI::BeginProperties("Square"))
    {
        return;
    }
    SUI::Property("Position");
    SUI::TextMono(FString::Format("{:.0f}, {:.0f}", Position.X, Position.Y));
    SUI::Property("Speed");
    SUI::Text(FString::Format("{:.0f} px/s", Speed));
    SUI::Property("Alternate color");
    SUI::Text(bUseAlternateColor ? "On" : "Off");
    SUI::EndProperties();
}
#endif

IMPLEMENT_GAME(MSandboxGame)
