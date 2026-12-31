#include "Application/Objects/MApplication.h"

#include "Application/Benchmark/Objects/MBenchmark.h"
#include "Application/Capture/Objects/MFrameCapture.h"
#include "Application/Console/Libraries/LEngineCommandsLibrary.h"
#include "Application/DeveloperTools/Libraries/LScriptedClicksLibrary.h"
#include "Application/DeveloperTools/Widgets/WDeveloperToolsWidget.h"
#include "Application/Libraries/LGameDrawingLibrary.h"
#include "Application/Objects/MApplicationClient.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Audio/Subsystems/SAudioSubsystem.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Platform/Objects/MSplash.h"
#include "Platform/Objects/MWindow.h"
#include "Platform/Types/FWindowSettings.h"
#include "Rendering/Libraries/LDebugShapesLibrary.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Registries/MPostProcessRegistry.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "Rendering/Types/FRenderFrame.h"
#include "Rendering/Types/FRenderSettings.h"
#include "Rendering/Widgets/WViewOverlayWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"

static constexpr FLogCategory LogApplication = FLogCategory("Application");

int32 MApplication::Run(MApplicationClient& Client)
{
    RunningClient = &Client;
    StartRun(Client);
    Clock.Start();
    while (!bExitRequested)
    {
        RunFrame(Client);
    }
    Client.OnShutdown(*this);

    // Ends the game's world while the client still exists, as its behaviors may use the client
    ResetWorld();
    RunningClient = nullptr;
    LLogLibrary::Info(LogApplication, "Exiting after {} frames.", Clock.GetFrameCount());
    return ExitCode;
}

void MApplication::StartRun(MApplicationClient& Client)
{
    // The game reads the benchmark in OnStart
    Benchmark = MBenchmark::Create(Desc.BenchmarkSeconds, Settings.GetSettings<FTimeSettings>().FixedStepRate);
    FrameCapture = MakeUnique<MFrameCapture>(*this, Desc);

    // The wait counts from now, before the scene opens, so loads made while it opens count too
    if (Benchmark.IsValid() || Desc.Golden.IsSet())
    {
        LoadWait.Emplace(LSystemLibrary::GetMonotonicNanoseconds());
    }

    // The player's actions and the startup scene's entities are there when the game starts
    if (Desc.bSetUpGame)
    {
        AddProjectInputActions();
    }
    if (Desc.bSetUpGame && Desc.StartupScene.IsValid())
    {
        if (const TResult<int32> Loaded = LoadScene(Desc.StartupScene); Loaded.IsError())
        {
            LLogLibrary::Error(LogApplication, "The startup scene cannot load: {}", Loaded.GetError().Message);
        }
    }
    Client.OnStart(*this);

    LEngineCommandsLibrary::RunStartCommands(Console, Desc);
}

void MApplication::EndSplash()
{
    // Shows the window with a picture before the splash goes, so nothing empty is seen
    if (Window->IsHidden())
    {
        Window->Show();
        return;
    }
    Splash.Reset();
}

void MApplication::RunFrame(MApplicationClient& Client)
{
    ENGINE_TRACE_FRAME();
    if (!Desc.IsAutomated())
    {
        // Before the input is read, so what the player does is as new as it can be in the frame
        ENGINE_TRACE_SCOPE("FrameLimit");
        Clock.WaitForRate(Settings.GetSettings<FRenderSettings>().MaxFrameRate);
    }
    StartBenchmarkPhase(EBenchmarkPhase::Frame);
    Session.GetSubsystem<SInputSubsystem>().BeginFrame();
    bool bCloseRequested = false;
    {
        ENGINE_TRACE_SCOPE("PumpEvents");
        LScriptedClicksLibrary::Apply(Desc.ScriptedClicks, Clock.GetFrameCount(), *Window);
        bCloseRequested = Window->PumpEvents();
    }

    // Closing the window asks the client first, which may keep running to ask about unsaved work
    if (bCloseRequested && Client.OnCloseRequested(*this))
    {
        RequestExit();
    }
    if (bExitRequested)
    {
        return;
    }

    // Nobody sees it, so it waits for the system in place of drawing
    SetAway(Client, ShouldBeAway());
    if (bAway)
    {
        Window->WaitForEvents(AwayWaitSeconds);
        Clock.Skip();
        return;
    }

    // Between two frames, so all of one is drawn in one size
    if (Desc.FollowsWindowSettings())
    {
        Window->ApplySettings(Settings.GetSettings<FWindowSettings>());
    }

    // Actions use real time and game time uses p.TimeScale. Benchmarks, picture tests and command files use a fixed step, so they do
    // the same on a slow computer
    const bool bFixedStep = Benchmark.IsValid() || Desc.Golden.IsSet() || Desc.bScripted;
    const float DeltaTime = Clock.BeginFrame(bFixedStep, GetFixedDeltaTime());
    Session.RunPhase(EFramePhase::BeginFrame, DeltaTime);
    // The game clock stands still while a run waits for assets, so every run starts the same
    const bool bWaiting = LoadWait.IsSet() && !LoadWait->IsOver();
    const bool bGameClockStill = LoadWait.IsSet() && LoadWait->IsHolding();
    const float GameDeltaTime = bGameClockStill ? 0.0f : DeltaTime * LMathLibrary::Clamp(GetTimeScale(), 0.0f, 10.0f);
    Renderer->NewUIFrame();
    UIContext->BeginFrame(DeltaTime);
    StartBenchmarkPhase(EBenchmarkPhase::FixedSteps);
    RunFixedSteps(Client, GameDeltaTime);
    StartBenchmarkPhase(EBenchmarkPhase::Update);
    UpdateFrame(Client, DeltaTime, GameDeltaTime);
    StartBenchmarkPhase(EBenchmarkPhase::Render);
    RenderFrame(Client, DeltaTime);
    FrameCapture->TakePictures();
    Clock.EndFrame();
    UpdateLoadWait();
    if (FrameCapture->IsLastFrame(LoadWait))
    {
        RequestExit();
    }
    StartBenchmarkPhase(EBenchmarkPhase::Present);
    {
        ENGINE_TRACE_SCOPE("Present");
        Renderer->EndFrame();
    }
    if (Renderer->HasStopped())
    {
        // In the usual way, so the game still saves
        LLogLibrary::Error(LogApplication, "The graphics driver stopped, so the program ends. Start it again.");
        RequestExit(1);
    }
    if (Splash.IsValid())
    {
        EndSplash();
    }
    if (Benchmark.IsValid())
    {
        EndBenchmarkFrame(bWaiting);
    }
}

void MApplication::RunFixedSteps(MApplicationClient& Client, float DeltaTime)
{
    const float FixedDeltaTime = GetFixedDeltaTime();
    const int32 Steps = Clock.TakeFixedSteps(DeltaTime, FixedDeltaTime, LMathLibrary::Max(GetMaxFixedStepsPerFrame(), 1));
    for (int32 Step = 0; Step < Steps; ++Step)
    {
        ENGINE_TRACE_SCOPE("FixedUpdate");
        Client.OnFixedUpdate(*this, FixedDeltaTime);
        if (IsWorldSteppingNow())
        {
            ENGINE_TRACE_SCOPE("World.FixedUpdate");
            GameWorld->FixedUpdate(FixedDeltaTime);
            WorldStepsLeft = LMathLibrary::Max(WorldStepsLeft - 1, 0);
        }
    }

    // The clock goes on for the client while the world is stopped, but the world's picture stands still
    if (bWorldRunning)
    {
        WorldBlend = GetFixedStepAlpha();
    }
    ENGINE_TRACE_COUNTER("Application.FixedSteps", Steps);
}

void MApplication::UpdateFrame(MApplicationClient& Client, float DeltaTime, float GameDeltaTime)
{
    ENGINE_TRACE_SCOPE("Update");
    Console.Update();
    Client.OnUpdate(*this, GameDeltaTime);
    if (GameQuit.IsSet())
    {
        const int32 Code = GameQuit.GetValue();
        GameQuit.Reset();
        Client.OnQuitGame(*this, Code);
    }
    if (bWorldRunning)
    {
        ENGINE_TRACE_SCOPE("World.Update");
        GameWorld->Update(GameDeltaTime, WorldBlend);
    }
    Session.RunPhase(EFramePhase::AfterWorld, DeltaTime);
#if !ENGINE_BUILD_SHIPPING
    if (DeveloperTools.IsValid())
    {
        DeveloperTools->Update();
    }
#endif
}

void MApplication::RenderFrame(MApplicationClient& Client, float DeltaTime)
{
    {
        ENGINE_TRACE_SCOPE("Render");
        // Each cache drops or reloads the assets whose files changed
        AssetRegistry->PollChanges();
        Session.RunPhase(EFramePhase::BeforeRender, DeltaTime);
        Renderer->BeginFrame(DeltaTime);
        if (Desc.bDrawWorld)
        {
            DrawWorld(Client);
        }
        else
        {
            Client.OnRenderBackground(*Renderer);
            Client.OnRender(*Renderer);
            WUICanvasWidget Canvas(FVector2::Zero(), LUILibrary::GetDisplaySize(), EUICanvasLayer::BehindPanels);
            Client.OnDrawUI(Canvas, {});
        }
    }
    ENGINE_TRACE_SCOPE("UI");
    Renderer->RenderUI(UIContext->EndFrame());
}

void MApplication::DrawWorld(MApplicationClient& Client)
{
    // The game fills the window's central area: what the menu bar and the docked panels leave free
    const FVector2 PixelScale = LUILibrary::GetPixelScale();
    const FVector2 GamePosition = LUILibrary::GetCentralPosition();
    const FVector2 GameSize = LUILibrary::GetCentralSize();
    const FVector2 GamePixels = GameSize * PixelScale;
    Renderer->SetViewport(GamePosition * PixelScale, GamePixels);

    // The world as the game sees it, into the central area
    const SDebugDrawSubsystem* const Debug = Session.FindSubsystem<SDebugDrawSubsystem>();
    const MRenderViewRegistry& Views = Registries.GetRegistry<MRenderViewRegistry>();
    ENGINE_TRACE_COUNTER("World.Entities", GameWorld->GetEntityCount());
    FGameDrawOptions Options;
    Options.Alpha = WorldBlend;
    Options.PictureSize = GamePixels;
    Options.PostProcesses = &Registries.GetRegistry<MPostProcessRegistry>();
    const FRenderFrame Frame = LGameDrawingLibrary::Draw(Client, *GameWorld, Debug, Views, *Renderer, *WorldRenderer, Options, FrozenCulling);
    Renderer->ResetViewport();
    WUICanvasWidget Canvas(GamePosition, GameSize, EUICanvasLayer::BehindPanels);
    const TOptional<FCameraView> View = LRenderFramesLibrary::GetCameraView(Frame, GameSize);
    const FUIFont Font = UIContext->GetToolFont(EUIFont::MonoSmall);
    LDebugShapesLibrary::DrawTexts(Frame.DebugShapes, View, Canvas, Font);
    Client.OnDrawUI(Canvas, View);

    // View tools go over the game's UI so its hints never hide them; golden probes come last
    if (Debug != nullptr)
    {
        WViewOverlayWidget::Draw(Canvas, Font, *Debug, Views, *Renderer, PixelScale);
    }
    FrameCapture->ReadProbes();
}

bool MApplication::IsLoading() const
{
    return Session.GetSubsystem<SRenderAssetsSubsystem>().IsLoading() || GameWorld->IsLoading() || (RunningClient != nullptr && RunningClient->IsLoading());
}

void MApplication::StartBenchmarkPhase(EBenchmarkPhase Phase)
{
    if (Benchmark.IsValid())
    {
        Benchmark->StartPhase(Phase);
    }
}

void MApplication::UpdateLoadWait()
{
    if (!LoadWait.IsSet() || LoadWait->IsOver() || LoadWait->Update(IsLoading(), LSystemLibrary::GetMonotonicNanoseconds()))
    {
        return;
    }
    if (LoadWait->HasTimedOut())
    {
        LLogLibrary::Error(LogApplication, "The assets still load after {:.0f} seconds; the run goes on without them.", LoadWait->GetSeconds());
    }
    else
    {
        LLogLibrary::Info(LogApplication, "Waited {:.2f} seconds for the assets to load; the game's clock stood still for {} frames.", LoadWait->GetSeconds(), LoadWait->GetHeldFrames());
    }
    if (Benchmark.IsValid())
    {
        Benchmark->SetAssetWait(LoadWait->GetSeconds(), !LoadWait->HasTimedOut());
    }
}

void MApplication::EndBenchmarkFrame(bool bWaiting)
{
    Benchmark->EndFrame(GameWorld->GetEntityCount(), Session.GetSubsystem<SAudioSubsystem>().GetPlayingCount(), bWaiting);
    if (Benchmark->IsDone())
    {
        // Costs on the GPU mean little without the size of the picture
        const FVector2 Size = Window->GetSizeInPixels();
        Benchmark->AddNote("Size", FString::Format("{:.0f}x{:.0f}", Size.X, Size.Y));
        Benchmark->Finish(Desc.Title, Desc.BenchmarkReportPath);
        // A run that measured a scene still loading is written, but fails
        RequestExit(Benchmark->HaveAssetsLoaded() ? 0 : 1);
    }
}
