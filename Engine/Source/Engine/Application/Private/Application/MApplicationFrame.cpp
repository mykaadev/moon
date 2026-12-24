#include "Application/MApplication.h"

#include "Application/Library/FGameDrawing.h"
#include "Application/MApplicationClient.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/MAudio.h"
#include "Benchmark/MBenchmark.h"
#include "Capture/MFrameCapture.h"
#include "Console/Library/FEngineCommands.h"
#include "Debug/MDebugDraw.h"
#include "DeveloperTools/Library/FScriptedClicks.h"
#include "DeveloperTools/UI/SDeveloperTools.h"
#include "Input/MInput.h"
#include "Misc/Library/FSystem.h"
#include "Platform/Data/FWindowSettings.h"
#include "Platform/MSplash.h"
#include "Platform/MWindow.h"
#include "Rendering/Data/FRenderFrame.h"
#include "Rendering/Library/FDebugShapes.h"
#include "Rendering/Library/FRenderFrames.h"
#include "Rendering/MPostProcesses.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/UI/SViewOverlay.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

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
    FLog::Info(LogApplication, "Exiting after {} frames.", Clock.GetFrameCount());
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
        LoadWait.Emplace(FSystem::GetMonotonicNanoseconds());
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
            FLog::Error(LogApplication, "The startup scene cannot load: {}", Loaded.GetError().Message);
        }
    }
    Client.OnStart(*this);

    FEngineCommands::RunStartCommands(Console, Desc);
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
    StartBenchmarkPhase(EBenchmarkPhase::Frame);
    Session.GetSubsystem<MInput>().BeginFrame();
    bool bCloseRequested = false;
    {
        ENGINE_TRACE_SCOPE("PumpEvents");
        bCloseRequested = Window->PumpEvents();
        FScriptedClicks::Apply(Desc.ScriptedClicks, Clock.GetFrameCount(), *UIContext);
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

    // A minimized window shows nothing, so wait instead of spinning; the sounds wait too, as loops need frames to go on
    const bool bMinimized = Window->IsMinimized();
    Session.GetSubsystem<MAudio>().SetHeld(bMinimized);
    if (bMinimized)
    {
        FSystem::Sleep(0.01);
        Clock.Skip();
        return;
    }

    // Between two frames, so all of one is drawn in one size
    if (Desc.FollowsWindowSettings())
    {
        Window->ApplySettings(Settings.GetSettings<FWindowSettings>());
    }

    // Actions use real time and game time uses p.TimeScale; benchmarks use a fixed step
    const float DeltaTime = Clock.BeginFrame(Benchmark.IsValid() || Desc.Golden.IsSet(), GetFixedDeltaTime());
    Session.RunPhase(EFramePhase::BeginFrame, DeltaTime);
    // The game clock stands still while a run waits for assets, so every run starts the same
    const bool bWaiting = LoadWait.IsSet() && !LoadWait->IsOver();
    const bool bGameClockStill = LoadWait.IsSet() && LoadWait->IsHolding();
    const float GameDeltaTime = bGameClockStill ? 0.0f : DeltaTime * FMath::Clamp(GetTimeScale(), 0.0f, 10.0f);
    Renderer->NewUIFrame();
    UIContext->BeginFrame();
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
    const int32 Steps = Clock.TakeFixedSteps(DeltaTime, FixedDeltaTime, FMath::Max(GetMaxFixedStepsPerFrame(), 1));
    for (int32 Step = 0; Step < Steps; ++Step)
    {
        ENGINE_TRACE_SCOPE("FixedUpdate");
        Client.OnFixedUpdate(*this, FixedDeltaTime);
        if (IsWorldSteppingNow())
        {
            ENGINE_TRACE_SCOPE("World.FixedUpdate");
            GameWorld->FixedUpdate(FixedDeltaTime);
            WorldStepsLeft = FMath::Max(WorldStepsLeft - 1, 0);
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
            SUICanvas Canvas(FVector2::Zero(), SUI::GetDisplaySize(), EUICanvasLayer::BehindPanels);
            Client.OnDrawUI(Canvas, {});
        }
    }
    ENGINE_TRACE_SCOPE("UI");
    Renderer->RenderUI(UIContext->EndFrame());
}

void MApplication::DrawWorld(MApplicationClient& Client)
{
    // The game fills the window's central area: what the menu bar and the docked panels leave free
    const FVector2 PixelScale = SUI::GetPixelScale();
    const FVector2 GamePosition = SUI::GetCentralPosition();
    const FVector2 GameSize = SUI::GetCentralSize();
    const FVector2 GamePixels = GameSize * PixelScale;
    Renderer->SetViewport(GamePosition * PixelScale, GamePixels);

    // The world as the game sees it, into the central area
    const MDebugDraw* const Debug = Session.FindSubsystem<MDebugDraw>();
    const MRenderViews& Views = Registries.GetRegistry<MRenderViews>();
    ENGINE_TRACE_COUNTER("World.Entities", GameWorld->GetEntityCount());
    FGameDrawOptions Options;
    Options.Alpha = WorldBlend;
    Options.PictureSize = GamePixels;
    Options.PostProcesses = &Registries.GetRegistry<MPostProcesses>();
    const FRenderFrame Frame = FGameDrawing::Draw(Client, *GameWorld, Debug, Views, *Renderer, *WorldRenderer, Options, FrozenCulling);
    Renderer->ResetViewport();
    SUICanvas Canvas(GamePosition, GameSize, EUICanvasLayer::BehindPanels);
    const TOptional<FCameraView> View = FRenderFrames::GetCameraView(Frame, GameSize);
    const FUIFont Font = UIContext->GetToolFont(EUIFont::MonoSmall);
    FDebugShapes::DrawTexts(Frame.DebugShapes, View, Canvas, Font);
    Client.OnDrawUI(Canvas, View);

    // View tools go over the game's UI so its hints never hide them; golden probes come last
    if (Debug != nullptr)
    {
        SViewOverlay::Draw(Canvas, Font, *Debug, Views, *Renderer, PixelScale);
    }
    FrameCapture->ReadProbes();
}

bool MApplication::IsLoading() const
{
    return Session.GetSubsystem<MRenderAssets>().IsLoading() || GameWorld->IsLoading() || (RunningClient != nullptr && RunningClient->IsLoading());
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
    if (!LoadWait.IsSet() || LoadWait->IsOver() || LoadWait->Update(IsLoading(), FSystem::GetMonotonicNanoseconds()))
    {
        return;
    }
    if (LoadWait->HasTimedOut())
    {
        FLog::Error(LogApplication, "The assets still load after {:.0f} seconds; the run goes on without them.", LoadWait->GetSeconds());
    }
    else
    {
        FLog::Info(LogApplication, "Waited {:.2f} seconds for the assets to load; the game's clock stood still for {} frames.", LoadWait->GetSeconds(), LoadWait->GetHeldFrames());
    }
    if (Benchmark.IsValid())
    {
        Benchmark->SetAssetWait(LoadWait->GetSeconds(), !LoadWait->HasTimedOut());
    }
}

void MApplication::EndBenchmarkFrame(bool bWaiting)
{
    Benchmark->EndFrame(GameWorld->GetEntityCount(), Session.GetSubsystem<MAudio>().GetPlayingCount(), bWaiting);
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
