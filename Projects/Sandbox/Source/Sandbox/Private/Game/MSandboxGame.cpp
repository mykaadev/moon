#include "Game/MSandboxGame.h"

#include "Assets/MAssetRegistry.h"
#include "Behaviors/MCameraPath.h"
#include "Behaviors/MViewTour.h"
#include "Benchmark/MBenchmark.h"
#include "Benchmarks/MSceneBenchmarkRun.h"
#include "Components/Data/Components.h"
#include "Console/MConsole.h"
#include "Game/UI/SSandboxNameTags.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Input/MInput.h"
#include "Misc/Library/FSystem.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Rendering/FCameraView.h"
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
    NameTags = MakeUnique<SSandboxNameTags>(Application.GetUI());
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

    // A run of the scene benchmarks opens no scene: it only waits on the scenes' own programs
    if (Application.GetCommandLine().HasFlag("BenchmarkScenes"))
    {
        Application.ResetWorld();
        StartSceneBenchmarks(Application);
        return;
    }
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

    if (Measured.IsEmpty())
    {
        FLog::Error(LogSandbox, "-Only names no scene: '{}'.", Only);
        Application.RequestExit(1);
        return;
    }

    // The reports go in the project's Saved folder, in a folder named after the time; an earlier
    // run to compare with is found from the project's folder too
    const FString ProjectFolder = FPath::Normalize(FPath::Combine(Application.GetAssetRegistry().GetContentDirectory(), ".."));
    const FString Folder = FPath::Combine(ProjectFolder, FString::Format("Saved/Benchmarks/{}", FSystem::GetLocalFileStamp()));
    const TOptional<FString> Compare = CommandLine.GetValue("Compare");
    const FString EarlierFolder = Compare.IsSet() ? FPath::Normalize(FPath::Combine(ProjectFolder, Compare.GetValue())) : FString();
    if (const TResult<void> Made = FFileSystem::CreateDirectories(Folder); Made.IsError())
    {
        FLog::Error(LogSandbox, "The benchmark folder cannot be made: {}", Made.GetError().Message);
        Application.RequestExit(1);
        return;
    }
    FLog::Info(LogSandbox, "Measuring {} scenes for {} seconds each, into '{}'.", Measured.Num(), Seconds, Folder);
    BenchmarkRun = MakeUnique<MSceneBenchmarkRun>(
        FPlatformPaths::GetExecutablePath(), MoveTemp(Measured), static_cast<float>(Seconds), Folder, EarlierFolder);
}

void MSandboxGame::OpenScene(MApplication& Application, int32 Index)
{
    // A view mode lasts for the whole program, so a scene's view tour must not leave its last view on
    if (bViewTourRan)
    {
        Application.GetConsole().Execute("show lit");
        bViewTourRan = false;
    }
    Application.ResetWorld();
    if (const TResult<int32> Loaded = Application.LoadScene(Scenes[Index].Id); Loaded.IsError())
    {
        FLog::Error(LogSandbox, "The scene {} cannot load: {}", FSandboxSceneList::GetPath(Scenes[Index]),
            Loaded.GetError().Message);
    }
    else
    {
        CurrentScene = Index;
    }
    StartScene(Application);
}

void MSandboxGame::StartScene(MApplication& Application)
{
    // A scene with a camera is flown through by the camera's Free Camera; otherwise the square shows
    bSceneMode = Application.GetWorld().FindViewCamera().IsValid();
    MBenchmark* const Benchmark = Application.GetBenchmark();
    if (Benchmark && Scenes.IsValidIndex(CurrentScene))
    {
        Benchmark->AddNote("Scene", FSandboxSceneList::GetPath(Scenes[CurrentScene]));
    }

    // A camera path flies only while a benchmark measures; otherwise the camera stays for the player
    if (!Benchmark)
    {
        Application.GetWorld().Each<FBehaviorListComponent>([](MEntity Entity, const FBehaviorListComponent&)
        {
            if (MCameraPath* const Path = Entity.FindBehavior<MCameraPath>())
            {
                Path->SetEnabled(false);
            }
        });
    }
    MInput& Input = Application.GetInput();
#if !ENGINE_BUILD_SHIPPING
    // The developer overlay shows at once with the square's panel, and hides for the scenes
    Application.GetUI().SetPanelsVisible(!bSceneMode);
#endif
    if (bSceneMode)
    {
        Input.DeactivateContext(SquareContext);
        FLog::Info(LogSandbox, "The camera's Free Camera flies it, and Escape quits.");
        return;
    }
    Input.ActivateContext(SquareContext);

    MRenderer& Renderer = Application.GetRenderer();
    Renderer.SetClearColor(BackgroundColor);
    Position = (Renderer.GetOutputSize() - SquareSize) * 0.5f;
    PreviousPosition = Position;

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
    if (!bSceneMode && !BenchmarkRun.IsValid())
    {
        MoveSquare(Application, FixedDeltaTime);
    }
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
    RunViewTours(Application);
    NameTags->Gather(Application.GetWorld());
    if (bSceneMode)
    {
        return;
    }
    if (Input.WasActionPressed(ColorAction))
    {
        bUseAlternateColor = !bUseAlternateColor;
    }

    FixedStepAlpha = Application.GetFixedStepAlpha();
}

void MSandboxGame::RunViewTours(MApplication& Application)
{
    MConsole& Console = Application.GetConsole();
    Application.GetWorld().Each<FBehaviorListComponent>([this, &Console](MEntity Entity, const FBehaviorListComponent&)
    {
        MViewTour* const Tour = Entity.FindBehavior<MViewTour>();
        if (const TOptional<FString> Command = Tour ? Tour->TakeCommand() : TOptional<FString>())
        {
            Console.Execute(Command.GetValue());
            bViewTourRan = true;
        }
    });
}

void MSandboxGame::OnRender(MRenderer& Renderer)
{
    if (bSceneMode || BenchmarkRun.IsValid())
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

void MSandboxGame::OnDrawUI(SUIPainter& Painter, const TOptional<FCameraView>& View)
{
    if (View.IsSet())
    {
        NameTags->Draw(Painter, View.GetValue());
    }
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
