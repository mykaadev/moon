#include "Application/MApplication.h"

#include "Application/Library/FApplicationSettings.h"
#include "Application/Library/FPhysicsShapes.h"
#include "Application/MApplicationClient.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/MAudio.h"
#include "Audio/MSoundPlayer.h"
#include "Benchmark/MBenchmark.h"
#include "Components/Data/Components.h"
#include "Console/Library/FEngineCommands.h"
#include "Debug/MDebugDraw.h"
#include "DeveloperTools/Library/FScriptedClicks.h"
#include "DeveloperTools/MFrameCapture.h"
#include "DeveloperTools/UI/SDeveloperTools.h"
#include "FileSystem/Library/FPath.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "Input/Library/FInputActionFile.h"
#include "Jobs/MJobSystem.h"
#include "Modules/FModuleContext.h"
#include "Modules/MModule.h"
#include "Platform/Library/FPlatformTime.h"
#include "Platform/MWindow.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/Data/FRenderFrame.h"
#include "Rendering/Library/FRenderFrames.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MWorldRenderer.h"
#include "Rendering/UI/SViewOverlay.h"
#include "SaveGame/MSaveGames.h"
#include "Scenes/Library/FScene.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIPainter.h"

static constexpr FLogCategory LogApplication{"Application"};

#if defined(__SANITIZE_ADDRESS__)
// Debug builds run LeakSanitizer when the program exits. Graphics drivers keep a few
// allocations until the process ends and are unloaded first, so their stacks show as
// "<unknown module>". Only those are ignored; leaks with known stacks are still reported
extern "C" const char* __lsan_default_suppressions()
{
    return "leak:<unknown module>\n";
}

extern "C" const char* __lsan_default_options()
{
    return "print_suppressions=0";
}
#endif

TResult<TUniquePtr<MApplication>> MApplication::Create(const FApplicationDesc& Desc)
{
    ENGINE_CHECKF(Desc.FixedUpdateRate > 0.0f, "FixedUpdateRate must be positive.");

    // From here on, an early return is safe: the destructor releases what exists
    TUniquePtr<MApplication> Application(new MApplication(Desc));
    if (Application->EngineSettings.FixedStepRate.Get() <= 0.0f)
    {
        return MakeError("p.FixedStepRate must be above 0, not {}.", Application->EngineSettings.FixedStepRate.Get());
    }
    TResult<void> Started = Application->StartPlatform();
    if (Started.IsOk())
    {
        Started = Application->StartProject();
    }
    if (Started.IsOk())
    {
        Started = Application->StartUI();
    }
    if (Started.IsError())
    {
        return Started.GetError();
    }
    FLog::Info(LogApplication, "Opened '{}' ({}x{}) with the {} video driver.", Desc.Title, Desc.WindowWidth, Desc.WindowHeight, MWindow::GetVideoDriver());
    return Application;
}

void MApplication::RegisterModuleTypes(MComponentRegistry& Types)
{
    for (const TUniquePtr<MModule>& Module : MModule::CreateLinked())
    {
        Module->RegisterTypes(Types);
    }
}

MApplication::MApplication(const FApplicationDesc& InDesc)
    : Desc(InDesc)
{
    Input = &Session.AddSubsystem<MInput>(ETickGroup::PrePhysics);
    for (const TOptional<EKey>& Key : {Desc.DeveloperKey, Desc.ConsoleKey})
    {
        if (Key.IsSet())
        {
            ToolKeys.Add(Key.GetValue());
        }
    }

    // The files come first, so each setting gets its value when it registers
    FApplicationSettings::LoadFiles(Settings, Desc);
    const TFunction<void()> OnRendererChanged = [this]()
    {
        if (Renderer.IsValid())
        {
            FApplicationSettings::ApplyToRenderer(EngineSettings, *Renderer);
        }
    };
    const TFunction<void()> OnAudioChanged = [this]()
    {
        if (Audio.IsValid())
        {
            FApplicationSettings::ApplyToAudio(EngineSettings, *Audio);
        }
    };
    const TFunction<void()> OnDebugShowChanged = [this]()
    {
        if (MDebugDraw* const Debug = Session.GetSubsystem<MDebugDraw>())
        {
            Debug->SetShownList(EngineSettings.DebugShow.Get());
        }
    };
    FApplicationSettings::Register(Settings, Desc, EngineSettings, OnRendererChanged, OnAudioChanged, OnDebugShowChanged);
    FEngineCommands::Register(*this);
}

TResult<void> MApplication::StartPlatform()
{
    TResult<TUniquePtr<MWindow>> NewWindow = MWindow::Create({
        .Title = Desc.Title,
        .Width = Desc.WindowWidth,
        .Height = Desc.WindowHeight,
        .bVulkan = true,
        .bOffscreen = Desc.bOffscreen,
    });
    if (NewWindow.IsError())
    {
        return NewWindow.GetError();
    }
    Window = NewWindow.StealValue();

    TResult<TUniquePtr<MRenderer>> NewRenderer = MRenderer::Create(*Window, EngineSettings.VSync.Get(), Desc.bValidation);
    if (NewRenderer.IsError())
    {
        return NewRenderer.GetError();
    }
    Renderer = NewRenderer.StealValue();
    FApplicationSettings::ApplyToRenderer(EngineSettings, *Renderer);
    Jobs = MakeUnique<MJobSystem>(MJobSystem::GetDefaultWorkerCount());
    return {};
}

TResult<void> MApplication::StartProject()
{
    TResult<TUniquePtr<MAssetRegistry>> NewRegistry = MAssetRegistry::Create(Desc.ContentDirectory);
    if (NewRegistry.IsError())
    {
        return NewRegistry.GetError();
    }
    AssetRegistry = NewRegistry.StealValue();
    FLog::Info(LogApplication, "Found {} asset(s) in '{}'.", AssetRegistry->Num(), Desc.ContentDirectory);

    // Files changed by other programs, such as an image editor, reload while the program runs
    AssetRegistry->WatchFiles();
    RenderAssets = TUniquePtr<MRenderAssets>(new MRenderAssets(*AssetRegistry, *Renderer, *Jobs));
    RenderAssets->GetLoader().SetReadCooked(Desc.bReadCooked);
    Flipbooks = MakeUnique<MFlipbookLibrary>(*AssetRegistry);

    // Automated runs keep their saves in memory, so they never change a player's progress
    SaveGames = MakeUnique<MSaveGames>(Desc.IsAutomated() ? FString() : Desc.SaveDirectory);
    Audio = MAudio::Create();
    FApplicationSettings::ApplyToAudio(EngineSettings, *Audio);
    StartModules();
    Prefabs = MakeUnique<MPrefabLibrary>(*AssetRegistry, ComponentTypes);
    ResetWorld();
    WorldRenderer = MakeUnique<MWorldRenderer>(*RenderAssets, *Renderer);
    if (Desc.GameSettings.IsValid())
    {
        if (const TResult<FString> Found = AssetRegistry->FindSourcePath(Desc.GameSettings, EAssetType::Data); Found.IsError())
        {
            return MakeError("Cannot find the game settings of the project: {}", Found.GetError().Message);
        }
        GameSettings = Desc.GameSettings;
    }
    return {};
}

void MApplication::StartModules()
{
    MDebugDraw* Debug = nullptr;
#if !ENGINE_BUILD_SHIPPING
    Debug = &Session.AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    FRenderViews::AddViews(*Debug);
#endif
    Modules = MModule::CreateLinked();
    for (const TUniquePtr<MModule>& Module : Modules)
    {
        Module->RegisterTypes(ComponentTypes);
    }
    const FModuleContext Context{
        .Types = ComponentTypes,
        .Session = Session,
        .Jobs = *Jobs,
        .Settings = Settings,
        .AssetRegistry = *AssetRegistry,
        .Loader = RenderAssets->GetLoader(),
        .Flipbooks = *Flipbooks,
        .Audio = *Audio,
        .Debug = Debug,
    };
    TArray<FString> Names;
    for (const TUniquePtr<MModule>& Module : Modules)
    {
        Module->Startup(Context);
        Names.Add(Module->GetName());
    }
    FLog::Info(LogApplication, "Started the modules: {}.", FString::Join(Names, ", "));
    if (Debug != nullptr)
    {
        Debug->SetShownList(EngineSettings.DebugShow.Get());
    }
}

TResult<void> MApplication::StartUI()
{
    TResult<TUniquePtr<MUIContext>> NewUIContext = MUIContext::Create(Settings, Window->GetPlatformHandle(), Window->GetUIScale());
    if (NewUIContext.IsError())
    {
        return NewUIContext.GetError();
    }
    UIContext = NewUIContext.StealValue();

    // Which panels are open is kept per user; automated runs start from the defaults and keep nothing
    if (!Desc.IsAutomated())
    {
        const TResult<FString> LayoutFile = FApplicationSettings::GetUserFile(Desc, "Layouts");
        if (const TResult<void> Loaded = LayoutFile.IsOk() ? UIContext->SetSettingsFile(LayoutFile.GetValue()) : TResult<void>(LayoutFile.GetError()); Loaded.IsError())
        {
            FLog::Warning(LogApplication, "{} The panels start with their defaults.", Loaded.GetError().Message);
        }
    }
#if !ENGINE_BUILD_SHIPPING
    if (Desc.DeveloperTools != EDeveloperTools::None)
    {
        // The overlay toggles with its key and draws its menu bar; docked panels always show
        const bool bOverlay = Desc.DeveloperTools == EDeveloperTools::Overlay;
        DeveloperTools = MakeUnique<SDeveloperTools>(*this, bOverlay ? Desc.DeveloperKey : TOptional<EKey>(), Desc.ConsoleKey);
        DeveloperTools->Start();
        UIContext->SetPanelsVisible(!bOverlay);
    }
#endif
    UIContext->SetDefaultLayout(Desc.DefaultLayout);
    UIContext->ApplyCommandLine(Desc.CommandLine);
    return Renderer->StartUI();
}

MApplication::~MApplication()
{
    // The world first, while the engine objects its systems may use still exist. After Run,
    // it is already empty: the game's own world ended at the end of Run
    GameWorld.Reset();
    WorldRenderer.Reset();
    for (int32 Index = Modules.Num() - 1; Index >= 0; --Index)
    {
        Modules[Index]->Shutdown();
    }
    Modules.Clear();
    Audio.Reset();
#if !ENGINE_BUILD_SHIPPING
    if (DeveloperTools.IsValid())
    {
        DeveloperTools->Stop();
        DeveloperTools.Reset();
    }
#endif
    if (Renderer.IsValid() && UIContext.IsValid())
    {
        Renderer->StopUI();
    }
    UIContext.Reset();
    RenderAssets.Reset();
    Renderer.Reset();
    Input->CloseGamepad();
    Window.Reset();
}

int32 MApplication::Run(MApplicationClient& Client)
{
    StartRun(Client);
    uint64 PreviousTime = FPlatformTime::GetNanoseconds();
    RunStartNanoseconds = PreviousTime;
    while (!bExitRequested)
    {
        RunFrame(Client, PreviousTime);
    }
    Client.OnShutdown(*this);

    // The game's world ends while the client still exists: its behaviors may use the client,
    // which the program destroys before the application. An empty world takes its place until
    // the application goes
    ResetWorld();
    FLog::Info(LogApplication, "Exiting after {} frames.", FrameCount);
    return ExitCode;
}

void MApplication::StartRun(MApplicationClient& Client)
{
    // A benchmark measures after two seconds of warm-up, while the assets load; the game reads it in OnStart
    if (Desc.BenchmarkSeconds.IsSet())
    {
        const float Rate = EngineSettings.FixedStepRate.Get();
        Benchmark = MakeUnique<MBenchmark>(static_cast<int32>(FMath::Ceil(Desc.BenchmarkSeconds.GetValue() * Rate)), static_cast<int32>(2.0f * Rate));
        FLog::Info(LogApplication, "Benchmark: measuring {} seconds of game time.", Desc.BenchmarkSeconds.GetValue());
    }
    FrameCapture = MakeUnique<MFrameCapture>(*this, Desc);

    // The startup scene's entities are there when the game starts
    if (Desc.StartupScene.IsValid())
    {
        if (const TResult<int32> Loaded = LoadScene(Desc.StartupScene); Loaded.IsError())
        {
            FLog::Error(LogApplication, "The startup scene cannot load: {}", Loaded.GetError().Message);
        }
    }
    Client.OnStart(*this);

    FEngineCommands::RunStartCommands(Console, Desc);
}

void MApplication::RunFrame(MApplicationClient& Client, uint64& PreviousTime)
{
    ENGINE_TRACE_FRAME();
    const uint64 FrameStart = FPlatformTime::GetNanoseconds();
    Input->BeginFrame();
    bool bCloseRequested = false;
    {
        ENGINE_TRACE_SCOPE("PollEvents");
        bCloseRequested = Input->PollEvents(*UIContext, *Window, ToolKeys);
        FScriptedClicks::Apply(Desc.ScriptedClicks, FrameCount, *UIContext);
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

    // A minimized window shows nothing, so wait instead of spinning
    if (Window->IsMinimized())
    {
        FPlatformTime::Sleep(10);
        PreviousTime = FPlatformTime::GetNanoseconds();
        return;
    }

    // Actions follow real time, so holding a key for half a second takes half a second at any
    // p.TimeScale; game time follows p.TimeScale, and the frame rate and the tools real time
    const float DeltaTime = AdvanceTime(PreviousTime);
    Input->UpdateActions(DeltaTime);
    const float GameDeltaTime = DeltaTime * FMath::Clamp(EngineSettings.TimeScale.Get(), 0.0f, 10.0f);
    Renderer->NewUIFrame();
    UIContext->BeginFrame();
    const uint64 StepsStart = FPlatformTime::GetNanoseconds();
    RunFixedSteps(Client, GameDeltaTime);
    const uint64 UpdateStart = FPlatformTime::GetNanoseconds();
    UpdateFrame(Client, DeltaTime, GameDeltaTime);
    const uint64 RenderStart = FPlatformTime::GetNanoseconds();
    RenderFrame(Client, DeltaTime);
    ++FrameCount;
    const bool bLastFrame = FrameCapture->IsLastFrame();
    const uint64 PresentStart = FPlatformTime::GetNanoseconds();
    {
        ENGINE_TRACE_SCOPE("Present");
        Renderer->EndFrame();
    }
    if (bLastFrame)
    {
        RequestExit();
    }
    if (Benchmark.IsValid())
    {
        EndBenchmarkFrame(FrameStart, StepsStart, UpdateStart, RenderStart, PresentStart);
    }
}

float MApplication::AdvanceTime(uint64& PreviousTime)
{
    // A benchmark or a golden-image test moves the game and the drawing on by one fixed step every frame, so every machine plays the same run
    const uint64 CurrentTime = FPlatformTime::GetNanoseconds();
    const bool bLockedStep = Benchmark.IsValid() || Desc.Golden.IsSet();
    const float DeltaTime = bLockedStep ? GetFixedDeltaTime() : FMath::Min(static_cast<float>(static_cast<double>(CurrentTime - PreviousTime) / 1.0e9), MaxDeltaTime);
    PreviousTime = CurrentTime;
    ++FrameRateFrames;
    FrameRateTime += DeltaTime;
    if (FrameRateTime >= FrameRateWindow)
    {
        FrameRate = static_cast<float>(FrameRateFrames) / FrameRateTime;
        FrameRateFrames = 0;
        FrameRateTime = 0.0f;
    }
    return DeltaTime;
}

void MApplication::RunFixedSteps(MApplicationClient& Client, float DeltaTime)
{
    const float FixedDeltaTime = GetFixedDeltaTime();
    FixedStepAccumulator += DeltaTime;

    int32 Steps = 0;
    while (FixedStepAccumulator >= FixedDeltaTime && Steps < FMath::Max(EngineSettings.MaxSteps.Get(), 1))
    {
        ENGINE_TRACE_SCOPE("FixedUpdate");
        Client.OnFixedUpdate(*this, FixedDeltaTime);
        if (IsWorldSteppingNow())
        {
            ENGINE_TRACE_SCOPE("World.FixedUpdate");
            GameWorld->FixedUpdate(FixedDeltaTime);
            bWorldStepPending = false;
        }
        FixedStepAccumulator -= FixedDeltaTime;
        ++Steps;
    }
    ENGINE_TRACE_COUNTER("Application.FixedSteps", Steps);

    // Too far behind: drop whole steps and keep the fraction for interpolation
    while (FixedStepAccumulator >= FixedDeltaTime)
    {
        FixedStepAccumulator -= FixedDeltaTime;
    }
}

void MApplication::UpdateFrame(MApplicationClient& Client, float DeltaTime, float GameDeltaTime)
{
    ENGINE_TRACE_SCOPE("Update");
    Client.OnUpdate(*this, GameDeltaTime);
    if (bWorldRunning)
    {
        ENGINE_TRACE_SCOPE("World.Update");
        GameWorld->Update(GameDeltaTime);
    }
    Audio->Update(DeltaTime);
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
        RenderAssets->Update();
        Audio->ForgetChanged(*AssetRegistry);
        Flipbooks->ForgetChanged();
        Prefabs->ForgetChanged();
        Renderer->BeginFrame(DeltaTime);
        if (Desc.bDrawWorld)
        {
            DrawWorld(Client);
        }
        else
        {
            Client.OnRenderBackground(*Renderer);
            Client.OnRender(*Renderer);
            SUIPainter Painter(FVector2::Zero(), SUI::GetDisplaySize(), EUIPainterLayer::BehindPanels);
            Client.OnDrawUI(Painter, {});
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
    const FVector2 GamePixels{GameSize.X * PixelScale.X, GameSize.Y * PixelScale.Y};
    Renderer->SetViewport({GamePosition.X * PixelScale.X, GamePosition.Y * PixelScale.Y}, GamePixels);

    // The world's frame as plain data, then drawing reads only that
    const MDebugDraw* const Debug = Session.GetSubsystem<MDebugDraw>();
    FRenderFrame Frame = FRenderFrames::Build(*GameWorld, GetFixedStepAlpha(), Debug);
    if (Debug != nullptr)
    {
        FPhysicsShapes::AddToFrame(*Debug, *GameWorld, GetFixedStepAlpha(), Frame);
    }
    FRenderViews::FreezeCulling(Debug, *GameWorld, GamePixels, Frame.Scene, FrozenCulling);
    ENGINE_TRACE_COUNTER("World.Entities", GameWorld->GetEntityCount());
    Renderer->Clear(FRenderViews::GetBackground(Frame.Scene.ViewMode, Renderer->GetClearColor()));
    WorldRenderer->ApplyCamera(Frame);
    WorldRenderer->DrawMeshes(*GameWorld, Frame);
    FRenderViews::DrawFrozenCulling(FrozenCulling, *GameWorld, *Renderer);

    // The game's own 2D drawing shows in the view mode too; the debug overlays draw over it as usual
    Renderer->SetViewMode(Frame.Scene.ViewMode);
    Client.OnRenderBackground(*Renderer);
    WorldRenderer->DrawSprites(Frame);
    Client.OnRender(*Renderer);
    Renderer->SetViewMode(ESceneViewMode::Lit);
    WorldRenderer->DrawDebug(Frame);
    Renderer->ResetViewport();
    SUIPainter Painter(GamePosition, GameSize, EUIPainterLayer::BehindPanels);
    const TOptional<FCameraView> View = FRenderFrames::GetCameraView(Frame, GameSize);
    const FUIFont Font = UIContext->GetToolFont(EUIFont::MonoSmall);
    MWorldRenderer::DrawDebugTexts(Frame.DebugShapes, View, Painter, Font);
    Client.OnDrawUI(Painter, View);

    // The view tools over the game's own UI, so its hints never hide them, then a golden run's own probes, so theirs are the ones read
#if !ENGINE_BUILD_SHIPPING
    if (Debug != nullptr)
    {
        SViewOverlay::Draw(Painter, Font, *Debug, *Renderer, PixelScale);
    }
#endif
    FrameCapture->ReadProbes();
}

void MApplication::EndBenchmarkFrame(uint64 FrameStart, uint64 StepsStart, uint64 UpdateStart, uint64 RenderStart, uint64 PresentStart)
{
    const uint64 FrameEnd = FPlatformTime::GetNanoseconds();
    Benchmark->AddPhase(EBenchmarkPhase::Frame, FrameEnd - FrameStart);
    Benchmark->AddPhase(EBenchmarkPhase::FixedSteps, UpdateStart - StepsStart);
    Benchmark->AddPhase(EBenchmarkPhase::Update, RenderStart - UpdateStart);
    Benchmark->AddPhase(EBenchmarkPhase::Render, PresentStart - RenderStart);
    Benchmark->AddPhase(EBenchmarkPhase::Present, FrameEnd - PresentStart);
    Benchmark->EndFrame(GameWorld->GetEntityCount(), Audio->GetPlayingCount());
    if (Benchmark->IsDone())
    {
        Benchmark->Finish(Desc.Title, Desc.BenchmarkReportPath);
        RequestExit();
    }
}

void MApplication::ResetWorld()
{
    // The sounds of the old world end with it
    Audio->StopAll();
    GameWorld = MWorld::Create(&ComponentTypes);
    GameWorld->SetSession(&Session);
    SetWorldRunning(bWorldRunning);
    bWorldStepPending = false;
}

void MApplication::SetWorldRunning(bool bRunning)
{
    bWorldRunning = bRunning;
    if (MSoundPlayer* const Sounds = GameWorld->GetSubsystem<MSoundPlayer>())
    {
        Sounds->SetPaused(!bRunning);
    }
}

void MApplication::SetUserSetting(FStringView Name, FStringView Value)
{
    if (const TResult<void> Set = Settings.SetValue(Name, Value, ESettingLayer::User); Set.IsError())
    {
        UIContext->Notify(EUINotify::Error, Set.GetError().Message);
        return;
    }

    // Automated runs have no user file, and keep the change for this run only
    if (Settings.GetFile(ESettingLayer::User).IsEmpty())
    {
        return;
    }
    if (const TResult<void> Saved = Settings.SaveFile(ESettingLayer::User); Saved.IsError())
    {
        UIContext->Notify(EUINotify::Error, Saved.GetError().Message);
    }
}

TResult<int32> MApplication::LoadScene(FAssetId Scene)
{
    // The mesh data of the scene before is freed, unless something still holds it
    RenderAssets->GetLoader().ReleaseUnused();
    const TResult<FString> SceneFile = AssetRegistry->FindSourcePath(Scene, EAssetType::Scene);
    if (SceneFile.IsError())
    {
        return SceneFile.GetError();
    }
    const TResult<int32> Loaded = FScene::Load(*GameWorld, ComponentTypes, *SceneFile, Prefabs.Get());
    if (Loaded.IsOk())
    {
        // The scene's background shows where nothing is drawn
        if (const MEntity SceneSettings = FScene::FindSettings(*GameWorld); SceneSettings.IsValid())
        {
            Renderer->SetClearColor(SceneSettings.Get<FSceneSettingsComponent>().Background);
        }
        FLog::Info(LogApplication, "Loaded the scene {} ({} entities).", FPath::GetBaseFileName(*SceneFile), *Loaded);
    }
    return Loaded;
}

TResult<void> MApplication::ReadGameSettings(const FStructInfo& Struct, void* OutValues) const
{
    return FApplicationSettings::ReadGameSettings(*AssetRegistry, GameSettings, Struct, OutValues);
}

TResult<void> MApplication::AddInputActions(FAssetId Id)
{
    const TResult<FInputActionSet> Set = FInputActionFile::Load(*AssetRegistry, Id);
    if (Set.IsError())
    {
        return Set.GetError();
    }
    return Input->AddActions(Set.GetValue());
}

double MApplication::GetRunSeconds() const
{
    return FPlatformTime::GetSecondsSince(RunStartNanoseconds);
}

void MApplication::RequestExit(int32 InExitCode)
{
    bExitRequested = true;
    if (ExitCode == 0)
    {
        ExitCode = InExitCode;
    }
}
