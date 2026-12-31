#include "Sandbox/Game/Objects/MSandboxGame.h"

#include "Application/Benchmark/Objects/MBenchmark.h"
#include "Application/Console/Objects/MConsole.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetSettings.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "GameUI/Objects/MWidgetScreen.h"
#include "GameUI/Types/GameUITypes.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Types/FCameraView.h"
#include "Sandbox/Behaviors/BCameraPathBehavior.h"
#include "Sandbox/Behaviors/BViewTourBehavior.h"
#include "Sandbox/Benchmarks/Objects/MSceneBenchmarkRun.h"
#include "Sandbox/Game/Objects/MSandboxTalker.h"
#include "Sandbox/Game/Types/FSandboxGameSettings.h"
#include "Sandbox/Game/Widgets/WSandboxNameTagsWidget.h"
#include "Sandbox/SceneMenu/Libraries/LSandboxSceneListLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "World/Objects/MWorld.h"

static constexpr FLogCategory LogSandbox("Sandbox");

void MSandboxGame::OnStart(MApplication& Application)
{
    NameTags = MakeUnique<WSandboxNameTagsWidget>(Application.GetUI());
    Talker = MakeUnique<MSandboxTalker>();
    if (const TResult<void> InputReady = SetUpInput(Application); InputReady.IsError())
    {
        LLogLibrary::Error(LogSandbox, "{}", InputReady.GetError().Message);
        Application.QuitGame(1);
        return;
    }
    LoadTouchControls(Application);

#if !ENGINE_BUILD_SHIPPING
    FUIPanelDesc Panel(PanelId, "Sandbox");
    Panel.Group = "Sandbox";
    Panel.Icon = EUIIcon::Box;
    Panel.bOpenByDefault = true;
    Panel.Draw = [this]()
    {
        DrawDebugPanel();
    };
    Application.GetUI().GetPanels().Register(MoveTemp(Panel));
#endif

    SetUpScenes(Application);
}

void MSandboxGame::LoadTouchControls(MApplication& Application)
{
    const TResult<FSandboxGameSettings> Settings = Application.ReadGameSettings<FSandboxGameSettings>();
    TResult<TUniquePtr<MWidgetScreen>> Loaded = Settings.IsError() ? TResult<TUniquePtr<MWidgetScreen>>(Settings.GetError())
                                                                   : MWidgetScreen::Load(Application, Settings.GetValue().TouchControls);
    if (Loaded.IsError())
    {
        LLogLibrary::Error(LogSandbox, "The controls for a touch screen cannot load: {}", Loaded.GetError().Message);
        return;
    }
    TouchControls = Loaded.StealValue();
}

void MSandboxGame::SetUpScenes(MApplication& Application)
{
    Scenes = LSandboxSceneListLibrary::Find(Application.GetSubsystem<MAssetRegistry>());

    // A run of the scene benchmarks opens no scene: it only waits on the scenes' own programs
    if (Application.GetCommandLine().HasFlag("BenchmarkScenes"))
    {
        Application.ResetWorld();
        StartSceneBenchmarks(Application);
        return;
    }
    // In the editor's play world the scene playing is the edited one, so no menu row is marked
    const FAssetId StartupScene = Application.SetsUpGame() ? Application.GetStartupScene() : FAssetId();
    CurrentScene = Scenes.IndexOfByPredicate([StartupScene](const FSandboxScene& Scene)
    {
        return Scene.Id == StartupScene;
    });

    // -Open picks a scene by its path, in place of the startup scene
    const TOptional<FString> Open = Application.GetCommandLine().GetValue("Open");
    const int32 Opened = Open.IsSet() ? LSandboxSceneListLibrary::FindByPath(Scenes, Open.GetValue()) : IndexNone;
    if (Open.IsSet() && Opened == IndexNone)
    {
        LLogLibrary::Error(LogSandbox, "-Open names no scene: '{}'. Write it Feature/Name, as Shadows/CutoutShadow.", Open.GetValue());
        Application.QuitGame(1);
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
    bSceneMenuOpen = Application.GetCommandLine().HasFlag("SceneMenu");
    LLogLibrary::Info(LogSandbox, "Tab opens the scene menu: {} scenes.", Scenes.Num());
}

void MSandboxGame::StartSceneBenchmarks(MApplication& Application)
{
    const FCommandLine& CommandLine = Application.GetCommandLine();
    const int64 Seconds = CommandLine.GetInt("BenchmarkScenes").Get(DefaultBenchmarkSeconds);
    const FString Only = CommandLine.GetValue("Only").Get(FString());
    TArray<FSandboxScene> Measured;
    for (const FSandboxScene& Scene : Scenes)
    {
        if (LSandboxSceneListLibrary::GetPath(Scene).View().Contains(Only, ECaseSensitivity::Insensitive))
        {
            Measured.Add(Scene);
        }
    }

    if (Measured.IsEmpty())
    {
        LLogLibrary::Error(LogSandbox, "-Only names no scene: '{}'.", Only);
        Application.QuitGame(1);
        return;
    }

    // The reports go in the project's Saved folder, in a folder named after the time
    const FString ProjectFolder = LPathLibrary::Normalize(LPathLibrary::Combine(Application.GetSubsystem<MAssetRegistry>().GetContentDirectory(), ".."));
    const FString Folder = LPathLibrary::Combine(ProjectFolder, FString::Format("Saved/Benchmarks/{}", LSystemLibrary::GetLocalFileStamp()));
    const TOptional<FString> Compare = CommandLine.GetValue("Compare");
    const FString EarlierFolder = Compare.IsSet() ? LPathLibrary::Normalize(LPathLibrary::Combine(ProjectFolder, Compare.GetValue())) : FString();
    if (const TResult<void> Made = LFileSystemLibrary::CreateDirectories(Folder); Made.IsError())
    {
        LLogLibrary::Error(LogSandbox, "The benchmark folder cannot be made: {}", Made.GetError().Message);
        Application.QuitGame(1);
        return;
    }
    LLogLibrary::Info(LogSandbox, "Measuring {} scenes for {} seconds each, into '{}'.", Measured.Num(), Seconds, Folder);
    BenchmarkRun = MakeUnique<MSceneBenchmarkRun>(
        LPlatformPathsLibrary::GetExecutablePath(), MoveTemp(Measured), static_cast<float>(Seconds), Folder, EarlierFolder,
        Application.GetSubsystem<MAssetRegistry>(), Application.GetSubsystem<MJobSystem>());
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
        LLogLibrary::Error(LogSandbox, "The scene {} cannot load: {}", LSandboxSceneListLibrary::GetPath(Scenes[Index]),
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
        // A run that reads the models' sources is reported apart from the cooked-file run
        Benchmark->AddNote("Scene", MSceneBenchmarkRun::GetReportName(Scenes[CurrentScene], !Application.GetSubsystem<MSettingRegistry>().GetSettings<FAssetSettings>().bReadCooked));
    }

    // A camera path flies only while a benchmark measures; otherwise the camera stays for the player
    if (!Benchmark)
    {
        Application.GetWorld().Each<CBehaviorListComponent>([](FEntity Entity, const CBehaviorListComponent&)
        {
            if (BCameraPathBehavior* const Path = Entity.FindBehavior<BCameraPathBehavior>())
            {
                Path->SetEnabled(false);
            }
        });
    }
    SInputSubsystem& Input = Application.GetSubsystem<SInputSubsystem>();
#if !ENGINE_BUILD_SHIPPING
    // The developer overlay shows at once with the square's panel, and hides for the scenes
    Application.GetUI().SetPanelsVisible(!bSceneMode);
#endif
    if (bSceneMode)
    {
        Input.DeactivateContext(SquareContext);
        LLogLibrary::Info(LogSandbox, "The camera's Free Camera flies it, and Escape quits.");
        return;
    }
    Input.ActivateContext(SquareContext);

    MRenderer& Renderer = Application.GetSubsystem<MRenderer>();
    Renderer.SetClearColor(BackgroundColor);
    Position = (Renderer.GetOutputSize() - SquareSize) * 0.5f;
    PreviousPosition = Position;

    LLogLibrary::Info(LogSandbox,
        "Arrow keys or WASD move, Space changes color, F1 shows or hides the developer overlay, and Escape quits.");
}

TResult<void> MSandboxGame::SetUpInput(MApplication& Application)
{
    SInputSubsystem& Input = Application.GetSubsystem<SInputSubsystem>();
    ENGINE_RETURN_IF_ERROR(Input.RequireActions(RequiredActions));
    QuitAction = Input.FindAction("Quit");
    MoveAction = Input.FindAction("SquareMove");
    ColorAction = Input.FindAction("SquareColor");
    SceneMenuAction = Input.FindAction("SceneMenu");
    Input.ActivateContext(GameContext);
    Input.ActivateContext(PointerContext);
    return Talker->SetUpInput(Application);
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
    const FVector2 Move = Application.GetSubsystem<SInputSubsystem>().GetAxis2D(MoveAction);
    const FVector2 Direction(Move.X, -Move.Y);

    // A diagonal moves as fast as a straight line; a stick pushed part of the way moves slower
    PreviousPosition = Position;
    Position += (Direction.Length() > 1.0f ? Direction.GetSafeNormal() : Direction) * Speed * FixedDeltaTime;

    const FVector2 MaxPosition = Application.GetSubsystem<MRenderer>().GetOutputSize() - SquareSize;
    Position.X = LMathLibrary::Clamp(Position.X, 0.0f, LMathLibrary::Max(MaxPosition.X, 0.0f));
    Position.Y = LMathLibrary::Clamp(Position.Y, 0.0f, LMathLibrary::Max(MaxPosition.Y, 0.0f));
}

void MSandboxGame::OnUpdate(MApplication& Application, float)
{
    const SInputSubsystem& Input = Application.GetSubsystem<SInputSubsystem>();
    if (Input.WasActionPressed(QuitAction))
    {
        Application.QuitGame();
        return;
    }
    if (BenchmarkRun.IsValid())
    {
        if (BenchmarkRun->Update())
        {
            Application.QuitGame(BenchmarkRun->Finish() ? 0 : 1);
        }
        LSystemLibrary::Sleep(BenchmarkWaitSeconds);
        return;
    }
    if (Input.WasActionPressed(SceneMenuAction))
    {
        bSceneMenuOpen = !bSceneMenuOpen;
    }
    if (PickedScene != IndexNone)
    {
        OpenScene(Application, PickedScene);
        PickedScene = IndexNone;
    }
    RunViewTours(Application);
    NameTags->Gather(Application.GetWorld());
    Talker->Update(Application);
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
    Application.GetWorld().Each<CBehaviorListComponent>([this, &Console](FEntity Entity, const CBehaviorListComponent&)
    {
        BViewTourBehavior* const Tour = Entity.FindBehavior<BViewTourBehavior>();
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

void MSandboxGame::OnDrawUI(const WUICanvasWidget& Canvas, const TOptional<FCameraView>& View)
{
    if (View.IsSet())
    {
        NameTags->Draw(Canvas, View.GetValue());
    }
    if (TouchControls.IsValid() && !BenchmarkRun.IsValid())
    {
        FWidgetBindings Bindings;
        Bindings.Flags.Add("Square", !bSceneMode);
        Bindings.Flags.Add("Fly", bSceneMode);
        TouchControls->Draw(Canvas, Bindings);
    }
    Talker->Draw(Canvas);
    DrawSceneMenu();
}

void MSandboxGame::DrawSceneMenu()
{
    if (!bSceneMenuOpen)
    {
        return;
    }
    if (LUILibrary::BeginWindow("Scenes", &bSceneMenuOpen))
    {
        // A row for each scene, under its feature; the open one is selected
        static constexpr FUIColumn Columns[] = {FUIColumn::Fixed("Feature", 130.0f), FUIColumn::Stretched("Scene")};
        if (LUILibrary::BeginTable("SceneMenu", Columns))
        {
            for (int32 Index = 0; Index < Scenes.Num(); ++Index)
            {
                LUILibrary::TableRow();
                LUILibrary::TableColumn();
                if (LUILibrary::SelectableRow(FString::Format("Scene{}", Index), Index == CurrentScene))
                {
                    PickedScene = Index;
                }
                LUILibrary::Text(Scenes[Index].Feature, EUITone::Muted);
                LUILibrary::TableColumn();
                LUILibrary::Text(Scenes[Index].Name);
            }
            LUILibrary::EndTable();
        }
    }
    LUILibrary::EndWindow();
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
    if (!LUILibrary::BeginProperties("Square"))
    {
        return;
    }
    LUILibrary::Property("Position");
    LUILibrary::TextMono(FString::Format("{:.0f}, {:.0f}", Position.X, Position.Y));
    LUILibrary::Property("Speed");
    LUILibrary::Text(FString::Format("{:.0f} px/s", Speed));
    LUILibrary::Property("Alternate color");
    LUILibrary::Text(bUseAlternateColor ? "On" : "Off");
    LUILibrary::EndProperties();
}
#endif

IMPLEMENT_GAME(MSandboxGame)
