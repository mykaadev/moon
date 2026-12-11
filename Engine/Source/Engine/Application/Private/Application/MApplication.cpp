#include "Application/MApplication.h"

#include "Application/Library/FApplicationCommandLine.h"
#include "Application/Library/FApplicationSettings.h"
#include "Application/Library/FGameDrawing.h"
#include "Application/MApplicationClient.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/MAudio.h"
#include "Benchmark/MBenchmark.h"
#include "Components/Data/Components.h"
#include "Console/Library/FEngineCommands.h"
#include "Debug/MDebugDraw.h"
#include "DeveloperTools/Library/FScriptedClicks.h"
#include "DeveloperTools/MFrameCapture.h"
#include "DeveloperTools/UI/SDeveloperTools.h"
#include "FileSystem/Library/FPath.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "Jobs/MJobSystem.h"
#include "Misc/Library/FSystem.h"
#include "Modules/FModuleContext.h"
#include "Modules/MModule.h"
#include "Platform/MWindow.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/Data/FRenderFrame.h"
#include "Rendering/Library/FDebugShapes.h"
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
#include "UI/Widgets/SUICanvas.h"

static constexpr FLogCategory LogApplication{"Application"};

#if defined(__SANITIZE_ADDRESS__)
// Graphics drivers free a few allocations only at exit and unload first, so their leaks show as
// "<unknown module>"; only those are ignored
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
    // From here on, an early return is safe: the destructor releases what exists
    ENGINE_CHECKF(Desc.FixedUpdateRate > 0.0f, "FixedUpdateRate must be positive.");
    TUniquePtr<MApplication> Application(new MApplication(Desc));
    if (Application->EngineSettings.FixedStepRate.Get() <= 0.0f)
    {
        return MakeError("p.FixedStepRate must be above 0, not {}.", Application->EngineSettings.FixedStepRate.Get());
    }
    ENGINE_RETURN_IF_ERROR(Application->StartPlatform());
    ENGINE_RETURN_IF_ERROR(Application->StartProject());
    ENGINE_RETURN_IF_ERROR(Application->StartUI());
    FLog::Info(LogApplication, "Opened '{}' ({}x{}) with the {} video driver.", Desc.Title, Desc.WindowWidth, Desc.WindowHeight, MWindow::GetVideoDriver());
    return Application;
}

MApplication::MApplication(const FApplicationDesc& InDesc)
    : Desc(InDesc)
{
    Input = &Session.AddSubsystem<MInput>(ETickGroup::PrePhysics);

    // The files come first, so each setting gets its value when it registers
    FApplicationSettings::LoadFiles(Settings, Desc);
    FApplicationSettings::Register(Settings, Desc, EngineSettings);
    FEngineCommands::Register(*this);
}

TResult<void> MApplication::StartPlatform()
{
    TResult<TUniquePtr<MWindow>> NewWindow = MWindow::Create({
        .Title = Desc.Title,
        .Width = Desc.WindowWidth,
        .Height = Desc.WindowHeight,
        .bGpuSurface = true,
        .bOffscreen = Desc.bOffscreen,
    });
    ENGINE_RETURN_IF_ERROR(NewWindow);
    Window = NewWindow.StealValue();

    TResult<TUniquePtr<MRenderer>> NewRenderer = MRenderer::Create(*Window, EngineSettings.VSync.Get(), Desc.bValidation);
    ENGINE_RETURN_IF_ERROR(NewRenderer);
    Renderer = NewRenderer.StealValue();
    FApplicationSettings::ConnectRenderer(Settings, EngineSettings, *Renderer);
    Jobs = MakeUnique<MJobSystem>(MJobSystem::GetDefaultWorkerCount());
    return {};
}

TResult<void> MApplication::StartProject()
{
    TResult<TUniquePtr<MAssetRegistry>> NewRegistry = MAssetRegistry::Create(Desc.ContentDirectory);
    ENGINE_RETURN_IF_ERROR(NewRegistry);
    AssetRegistry = NewRegistry.StealValue();
    FLog::Info(LogApplication, "Found {} asset(s) in '{}'.", AssetRegistry->Num(), Desc.ContentDirectory);

    // -Scene=Arena names the startup scene as the asset commands do: by name or path
    FApplicationCommandLine::ResolveStartupScene(Desc, *AssetRegistry);

    // Files changed by other programs, such as an image editor, reload while the program runs
    AssetRegistry->WatchFiles();
    RenderAssets = TUniquePtr<MRenderAssets>(new MRenderAssets(*AssetRegistry, *Renderer, *Jobs));
    RenderAssets->GetLoader().SetReadCooked(Desc.bReadCooked);
    Flipbooks = MakeUnique<MFlipbookLibrary>(*AssetRegistry);

    // Automated runs keep their saves in memory, so they never change a player's progress
    SaveGames = MakeUnique<MSaveGames>(Desc.IsAutomated() ? FString() : Desc.SaveDirectory);
    Audio = MAudio::Create();
    FApplicationSettings::ConnectAudio(Settings, EngineSettings, *Audio);
    StartModules();
    Prefabs = MakeUnique<MPrefabLibrary>(*AssetRegistry, GetComponentTypes());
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
    MModule::RegisterAll(Modules, Registries);
    MComponentRegistry& ComponentTypes = GetComponentTypes();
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
    MModule::StartupAll(Modules, Context);
    Session.Start(ComponentTypes);
    if (Debug != nullptr)
    {
        FApplicationSettings::ConnectDebugDraw(Settings, EngineSettings, *Debug);
    }
}

TResult<void> MApplication::StartUI()
{
    TResult<TUniquePtr<MUIContext>> NewUIContext = MUIContext::Create(Settings, Registries.Get<MUIPanelRegistry>(), *Window);
    ENGINE_RETURN_IF_ERROR(NewUIContext);
    UIContext = NewUIContext.StealValue();

    // The keys of the developer tools reach the input while the UI has the keyboard
    const TOptional<EKey> DeveloperKeys[] = {Desc.DeveloperKey, Desc.ConsoleKey};
    TArray<EKey> ToolKeys;
    for (const TOptional<EKey>& Key : DeveloperKeys)
    {
        if (Key.IsSet())
        {
            ToolKeys.Add(Key.GetValue());
        }
    }
    Input->ListenTo(*Window, MoveTemp(ToolKeys));

    FApplicationSettings::LoadLayouts(Desc, *UIContext);
#if !ENGINE_BUILD_SHIPPING
    DeveloperTools = SDeveloperTools::Create(*this, Desc);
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
    MModule::ShutdownAll(Modules);
    Audio.Reset();
#if !ENGINE_BUILD_SHIPPING
    DeveloperTools.Reset();
#endif
    if (Renderer.IsValid() && UIContext.IsValid())
    {
        Renderer->StopUI();
    }
    UIContext.Reset();
    RenderAssets.Reset();
    Renderer.Reset();
    Input->Disconnect();
    Window.Reset();
}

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

    // The game's world ends while the client still exists: its behaviors may use the client,
    // which the program destroys before the application. An empty world takes its place until
    // the application goes
    ResetWorld();
    RunningClient = nullptr;
    FLog::Info(LogApplication, "Exiting after {} frames.", Clock.GetFrameCount());
    return ExitCode;
}

void MApplication::StartRun(MApplicationClient& Client)
{
    // The game reads the benchmark in OnStart
    Benchmark = MBenchmark::Create(Desc.BenchmarkSeconds, EngineSettings.FixedStepRate.Get());
    FrameCapture = MakeUnique<MFrameCapture>(*this, Desc);

    // The wait counts from now, before the scene opens, so loads made while it opens count too
    if (Benchmark.IsValid() || Desc.Golden.IsSet())
    {
        LoadWait.Emplace(FSystem::GetMonotonicNanoseconds());
    }

    // The startup scene's entities are there when the game starts
    if (Desc.StartupScene.IsValid() && Desc.bLoadStartupScene)
    {
        if (const TResult<int32> Loaded = LoadScene(Desc.StartupScene); Loaded.IsError())
        {
            FLog::Error(LogApplication, "The startup scene cannot load: {}", Loaded.GetError().Message);
        }
    }
    Client.OnStart(*this);

    FEngineCommands::RunStartCommands(Console, Desc);
}

void MApplication::RunFrame(MApplicationClient& Client)
{
    ENGINE_TRACE_FRAME();
    StartBenchmarkPhase(EBenchmarkPhase::Frame);
    Input->BeginFrame();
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

    // A minimized window shows nothing, so wait instead of spinning
    if (Window->IsMinimized())
    {
        FSystem::Sleep(0.01);
        Clock.Skip();
        return;
    }

    // Actions follow real time, so holding a key for half a second takes half a second at any
    // p.TimeScale; game time follows p.TimeScale, and the frame rate and the tools real time.
    // A benchmark or a golden-image test moves on by one fixed step every frame, so every machine plays the same run
    const float DeltaTime = Clock.BeginFrame(Benchmark.IsValid() || Desc.Golden.IsSet(), GetFixedDeltaTime());
    Input->UpdateActions(DeltaTime);
    Session.RunPhase(EFramePhase::BeginFrame, DeltaTime);
    // While a benchmark or a golden-image test waits for its assets the game's clock stands still,
    // so work that follows game time or fixed steps starts every run from the same state
    const bool bWaiting = LoadWait.IsSet() && !LoadWait->IsOver();
    const bool bGameClockStill = LoadWait.IsSet() && LoadWait->IsHolding();
    const float GameDeltaTime = bGameClockStill ? 0.0f : DeltaTime * FMath::Clamp(EngineSettings.TimeScale.Get(), 0.0f, 10.0f);
    Renderer->NewUIFrame();
    UIContext->BeginFrame();
    StartBenchmarkPhase(EBenchmarkPhase::FixedSteps);
    RunFixedSteps(Client, GameDeltaTime);
    StartBenchmarkPhase(EBenchmarkPhase::Update);
    UpdateFrame(Client, DeltaTime, GameDeltaTime);
    StartBenchmarkPhase(EBenchmarkPhase::Render);
    RenderFrame(Client, DeltaTime);
    FrameCapture->SavePictures();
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
    if (Benchmark.IsValid())
    {
        EndBenchmarkFrame(bWaiting);
    }
}

void MApplication::RunFixedSteps(MApplicationClient& Client, float DeltaTime)
{
    const float FixedDeltaTime = GetFixedDeltaTime();
    const int32 Steps = Clock.TakeFixedSteps(DeltaTime, FixedDeltaTime, FMath::Max(EngineSettings.MaxSteps.Get(), 1));
    for (int32 Step = 0; Step < Steps; ++Step)
    {
        ENGINE_TRACE_SCOPE("FixedUpdate");
        Client.OnFixedUpdate(*this, FixedDeltaTime);
        if (IsWorldSteppingNow())
        {
            ENGINE_TRACE_SCOPE("World.FixedUpdate");
            GameWorld->FixedUpdate(FixedDeltaTime);
            bWorldStepPending = false;
        }
    }
    ENGINE_TRACE_COUNTER("Application.FixedSteps", Steps);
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
        RenderAssets->Update();
        Audio->ForgetChanged(*AssetRegistry);
        Flipbooks->ForgetChanged();
        Prefabs->ForgetChanged();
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
    const MDebugDraw* const Debug = Session.Find<MDebugDraw>();
    ENGINE_TRACE_COUNTER("World.Entities", GameWorld->GetEntityCount());
    FGameDrawOptions Options;
    Options.Alpha = GetFixedStepAlpha();
    Options.PictureSize = GamePixels;
    const FRenderFrame Frame = FGameDrawing::Draw(Client, *GameWorld, Debug, *Renderer, *WorldRenderer, Options, FrozenCulling);
    Renderer->ResetViewport();
    SUICanvas Canvas(GamePosition, GameSize, EUICanvasLayer::BehindPanels);
    const TOptional<FCameraView> View = FRenderFrames::GetCameraView(Frame, GameSize);
    const FUIFont Font = UIContext->GetToolFont(EUIFont::MonoSmall);
    FDebugShapes::DrawTexts(Frame.DebugShapes, View, Canvas, Font);
    Client.OnDrawUI(Canvas, View);

    // The view tools over the game's own UI, so its hints never hide them, then a golden run's own probes, so theirs are the ones read
    if (Debug != nullptr)
    {
        SViewOverlay::Draw(Canvas, Font, *Debug, *Renderer, PixelScale);
    }
    FrameCapture->ReadProbes();
}

bool MApplication::IsLoading() const
{
    return RenderAssets->IsLoading() || GameWorld->IsLoading() || (RunningClient != nullptr && RunningClient->IsLoading());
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
    Benchmark->EndFrame(GameWorld->GetEntityCount(), Audio->GetPlayingCount(), bWaiting);
    if (Benchmark->IsDone())
    {
        Benchmark->Finish(Desc.Title, Desc.BenchmarkReportPath);
        // A run that measured a scene still loading is written, but fails
        RequestExit(Benchmark->HaveAssetsLoaded() ? 0 : 1);
    }
}

void MApplication::ResetWorld()
{
    // The sounds of the old world end with it
    Audio->StopAll();
    GameWorld = MWorld::Create(&GetComponentTypes());
    GameWorld->SetSession(&Session);
    SetWorldRunning(bWorldRunning);
    bWorldStepPending = false;
}

void MApplication::SetWorldRunning(bool bRunning)
{
    bWorldRunning = bRunning;
    Session.SetPaused(!bRunning);
    GameWorld->SetPaused(!bRunning);
}

void MApplication::SetUserSetting(FStringView Name, FStringView Value)
{
    if (const TResult<void> Set = SetSetting(Name, Value, ESettingLayer::User); Set.IsError())
    {
        UIContext->Notify(EUINotify::Error, Set.GetError().Message);
    }
}

TResult<void> MApplication::SetSetting(FStringView Name, FStringView Value, ESettingLayer Layer)
{
    return FApplicationSettings::SetSetting(Settings, Name, Value, Layer);
}

TResult<void> MApplication::ResetSetting(FStringView Name, ESettingLayer Layer)
{
    return FApplicationSettings::ResetSetting(Settings, Name, Layer);
}

TResult<int32> MApplication::LoadScene(FAssetId Scene)
{
    // The mesh data of the scene before is freed, unless something still holds it
    RenderAssets->GetLoader().ReleaseUnused();
    const TResult<FString> SceneFile = AssetRegistry->FindSourcePath(Scene, EAssetType::Scene);
    ENGINE_RETURN_IF_ERROR(SceneFile);
    const TResult<int32> Loaded = FScene::Load(*GameWorld, GetComponentTypes(), *SceneFile, Prefabs.Get());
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

TResult<const FStructInfo*> MApplication::FindGameSettingsStruct(FAssetId File) const
{
    return FApplicationSettings::FindGameSettingsStruct(*AssetRegistry, Registries.Get<MComponentRegistry>(), File);
}

TResult<void> MApplication::ReadGameSettings(FAssetId File, const FStructInfo& Struct, void* OutValues) const
{
    return FApplicationSettings::ReadGameSettings(*AssetRegistry, File, Struct, OutValues);
}

TResult<void> MApplication::WriteGameSettings(FAssetId File, const FStructInfo& Struct, const void* Values) const
{
    return FApplicationSettings::WriteGameSettings(*AssetRegistry, File, Struct, Values);
}

TResult<void> MApplication::AddInputActions(FAssetId Id)
{
    return Input->AddActions(*AssetRegistry, Id);
}

void MApplication::SavePicture(FStringView Path, FStringView PanelId, TFunction<void(TResult<void>)> OnSaved)
{
    FrameCapture->AddPicture(Path, PanelId, MoveTemp(OnSaved));
}

void MApplication::CancelPictures()
{
    FrameCapture->CancelPictures();
}

void MApplication::RequestExit(int32 InExitCode)
{
    bExitRequested = true;
    if (ExitCode == 0)
    {
        ExitCode = InExitCode;
    }
}
