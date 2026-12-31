#include "Application/Objects/MApplication.h"

#include "Application/Benchmark/Objects/MBenchmark.h"
#include "Application/Capture/Objects/MFrameCapture.h"
#include "Application/Console/Libraries/LEngineCommandsLibrary.h"
#include "Application/DeveloperTools/Widgets/WDeveloperToolsWidget.h"
#include "Application/Libraries/LApplicationCommandLineLibrary.h"
#include "Application/Libraries/LApplicationSettingsLibrary.h"
#include "Application/Objects/MApplicationClient.h"
#include "Application/SaveGame/Objects/MSaveGames.h"
#include "Application/Types/FLogSettings.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetSettings.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Audio/Subsystems/SAudioSubsystem.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Misc/Libraries/LTerminalLibrary.h"
#include "Core/Modules/Objects/MModule.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"
#include "Platform/Objects/MSplash.h"
#include "Platform/Objects/MWindow.h"
#include "Platform/Types/FWindowSettings.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Objects/MWorldRenderer.h"
#include "Rendering/Registries/MDetailRulesRegistry.h"
#include "Rendering/Registries/MPostProcessRegistry.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Registries/MUIPanelRegistry.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

static constexpr FLogCategory LogApplication = FLogCategory("Application");

TResult<TUniquePtr<MApplication>> MApplication::Create(const FApplicationDesc& Desc)
{
    // From here on, an early return is safe: the destructor releases what exists
    TUniquePtr<MApplication> Application(new MApplication(Desc));
    if (Desc.Splash.IsSet() && !Desc.IsAutomated() && !Desc.bOffscreen)
    {
        Application->Splash = MSplash::Open(*Desc.Splash);
    }
    Application->StartModules();
    ENGINE_RETURN_IF_ERROR(Application->StartPlatform());
    ENGINE_RETURN_IF_ERROR(Application->StartProject());
    ENGINE_RETURN_IF_ERROR(Application->StartUI());

    // The program has its own window now; a start that fails says why in the terminal
    LTerminalLibrary::CloseOwnWindow();
    const FVector2 Size = Application->Window->GetSizeInPixels();
    LLogLibrary::Info(LogApplication, "Opened '{}' ({:.0f}x{:.0f}) with the {} video driver.", Desc.Title, Size.X, Size.Y, MWindow::GetVideoDriver());
    return Application;
}

MApplication::MApplication(const FApplicationDesc& InDesc)
    : Desc(InDesc)
{
    // The files come first, so each setting gets its value when it registers
    LApplicationSettingsLibrary::LoadFiles(Settings, Desc);
    LEngineCommandsLibrary::Register(*this);
}

void MApplication::ShowStartStep(FStringView Text, float Progress)
{
    if (Splash.IsValid())
    {
        Splash->SetStep(Text, Progress);
    }
}

TResult<void> MApplication::StartPlatform()
{
    ShowStartStep("Starting the graphics", 0.1f);
    FWindowDesc WindowDesc;
    WindowDesc.Title = Desc.Title;
    WindowDesc.Width = Desc.WindowWidth;
    WindowDesc.Height = Desc.WindowHeight;
    WindowDesc.bGpuSurface = true;
    WindowDesc.bOffscreen = Desc.bOffscreen;
    WindowDesc.bHidden = Splash.IsValid() || Desc.FollowsWindowSettings();
    TResult<TUniquePtr<MWindow>> NewWindow = MWindow::Create(WindowDesc);
    ENGINE_RETURN_IF_ERROR(NewWindow);
    Window = NewWindow.StealValue();
    if (Desc.FollowsWindowSettings())
    {
        // Still hidden, so it is first seen in its size
        Window->ApplySettings(Settings.GetSettings<FWindowSettings>());
        if (!Splash.IsValid())
        {
            Window->Show();
        }
    }

    TResult<TUniquePtr<MRenderer>> NewRenderer = MRenderer::Create(
        *Window, Settings, Registries.GetRegistry<MDetailRulesRegistry>(), Desc.bValidation);
    ENGINE_RETURN_IF_ERROR(NewRenderer);
    Renderer = NewRenderer.StealValue();
    ENGINE_RETURN_IF_ERROR(Renderer->AddPostProcesses(Registries.GetRegistry<MPostProcessRegistry>()));

    TResult<TUniquePtr<MUIContext>> NewUIContext = MUIContext::Create(Settings, Registries.GetRegistry<MUIPanelRegistry>(), *Window);
    ENGINE_RETURN_IF_ERROR(NewUIContext);
    UIContext = NewUIContext.StealValue();
    Jobs = MakeUnique<MJobSystem>(MJobSystem::GetDefaultWorkerCount());
    return {};
}

TResult<void> MApplication::StartProject()
{
    ShowStartStep("Finding the assets", 0.45f);
    // A Shipping build's modules have their content next to the executable
    TArray<FModuleContent> ModuleContent = MModule::GetContentFolders();
    for (FModuleContent& Content : ModuleContent)
    {
        Content.Directory = LPathLibrary::Combine(LPlatformPathsLibrary::GetExecutableDirectory(), Content.Directory);
    }
    TResult<TUniquePtr<MAssetRegistry>> NewRegistry =
        MAssetRegistry::Create(Desc.ContentDirectory, Registries.GetRegistry<MAssetTypeRegistry>(), MoveTemp(ModuleContent), Jobs.Get());
    ENGINE_RETURN_IF_ERROR(NewRegistry);
    AssetRegistry = NewRegistry.StealValue();
    LLogLibrary::Info(LogApplication, "Found {} asset(s) in '{}' and the modules.", AssetRegistry->Num(), Desc.ContentDirectory);

    // -Scene=Arena names the startup scene as the asset commands do: by name or path
    LApplicationCommandLineLibrary::ResolveStartupScene(Desc, *AssetRegistry);

    // Files changed by other programs, such as an image editor, reload while the program runs
    AssetRegistry->WatchFiles();
    AssetLoader = MakeUnique<MAssetLoader>(*AssetRegistry, Jobs.Get(), Settings.GetSettings<FAssetSettings>());

    // Automated runs keep their saves in memory, so they never change a player's progress
    SaveGames = MakeUnique<MSaveGames>(Desc.IsAutomated() ? FString() : Desc.SaveDirectory);
    StartSession();
    ResetWorld();
    WorldRenderer = MakeUnique<MWorldRenderer>(Session.GetSubsystem<SRenderAssetsSubsystem>(), Session.GetSubsystem<MAssetLoader>(), *Renderer);
    if (Desc.GameSettings.IsValid())
    {
        if (const TResult<FString> Found = AssetRegistry->FindFile(Desc.GameSettings, FAssetsAssetTypes::Data); Found.IsError())
        {
            return MakeError("Cannot find the game settings of the project: {}", Found.GetError().Message);
        }
        GameSettings = Desc.GameSettings;
    }
    return {};
}

void MApplication::StartModules()
{
    Modules = MModule::CreateLinked();
    MModule::RegisterAll(Modules, Registries);

    // The log writes what log.Level asks from the start, and again after each change
    LLogLibrary::SetMinimumLevel(Settings.GetSettings<FLogSettings>().Level);
    Settings.AddOnStructChanged(this, [this](const FStructInfo& Struct)
    {
        if (&Struct == &LReflectionLibrary::GetStruct<FLogSettings>())
        {
            LLogLibrary::SetMinimumLevel(Settings.GetSettings<FLogSettings>().Level);
        }
    });
}

void MApplication::StartSession()
{
    // The program's objects, which the subsystems find through the session
    Session.Seed(static_cast<const FApplicationDesc&>(Desc));
    Session.Seed(static_cast<const MFrameClock&>(Clock));
    Session.Seed(*Jobs);
    Session.Seed(Settings);
    Session.Seed(Console);
    Session.Seed(*AssetRegistry);
    Session.Seed(*Window);
    Session.Seed(*Renderer);
    Session.Seed(*AssetLoader);
    Session.Seed(*SaveGames);
    Session.Seed(*UIContext);
    Session.Seed(GetComponentTypes());
    Session.Seed(Registries.GetRegistry<MDebugCategoryRegistry>());

    // Only the developer tools find the panels and the commands, so others add none
    if (Desc.DeveloperTools != EDeveloperTools::None)
    {
        Session.Seed(Registries.GetRegistry<MUIPanelRegistry>());
        Session.Seed(Registries.GetRegistry<MCommandRegistry>());
    }
    Session.Start(GetComponentTypes());
}

TResult<void> MApplication::StartUI()
{
    ShowStartStep("Preparing the panels", 0.6f);

    // The keys of the developer tools reach the input while the UI has the keyboard
    const TOptional<EKey> DeveloperKeys[] = {Desc.DeveloperKey, Desc.CommandBarKey};
    TArray<EKey> ToolKeys;
    for (const TOptional<EKey>& Key : DeveloperKeys)
    {
        if (Key.IsSet())
        {
            ToolKeys.Add(Key.GetValue());
        }
    }
    Session.GetSubsystem<SInputSubsystem>().ListenTo(*Window, MoveTemp(ToolKeys));

    LApplicationSettingsLibrary::LoadLayouts(Desc, *UIContext);
#if !ENGINE_BUILD_SHIPPING
    DeveloperTools = WDeveloperToolsWidget::Create(*this, Desc);
#endif
    UIContext->SetDefaultLayout(Desc.DefaultLayout);
    UIContext->ApplyCommandLine(Desc.CommandLine);
    return Renderer->StartUI();
}

WCommandBarWidget* MApplication::GetCommandBar()
{
#if !ENGINE_BUILD_SHIPPING
    return DeveloperTools.IsValid() ? &DeveloperTools->GetCommandBar() : nullptr;
#else
    return nullptr;
#endif
}

MApplication::~MApplication()
{
    // Resets the world first, while engine objects its systems use still exist; empty after Run
    GameWorld.Reset();
    WorldRenderer.Reset();
#if !ENGINE_BUILD_SHIPPING
    DeveloperTools.Reset();
#endif
    if (Renderer.IsValid())
    {
        Renderer->StopUI();
    }

    // The session's subsystems, the input and the audio among them, end before the objects it seeded
    Session.Stop();
    UIContext.Reset();
    AssetLoader.Reset();
    Renderer.Reset();
    Window.Reset();
    Settings.RemoveOnStructChanged(this);
}

void MApplication::ResetWorld()
{
    if (RunningClient != nullptr)
    {
        RunningClient->OnWorldReset();
    }

    // The sounds of the old world end with it
    Session.GetSubsystem<SAudioSubsystem>().StopAll();
    GameWorld = MWorld::Create(&GetComponentTypes(), EWorldType::Game, &Session);
    SetWorldRunning(bWorldRunning);
    WorldStepsLeft = 0;
}

void MApplication::SetWorldRunning(bool bRunning)
{
    bWorldRunning = bRunning;
    Session.SetPaused(!bRunning);
    GameWorld->SetPaused(!bRunning);
}

void MApplication::GoAway(double Seconds)
{
    AwayUntil = LSystemLibrary::GetMonotonicNanoseconds() + static_cast<uint64>(LMathLibrary::Max(Seconds, 0.0) * 1.0e9);
}

bool MApplication::ShouldBeAway() const
{
    // A window that did not show yet has no focus either
    const bool bOtherWindow = Desc.FollowsWindowSettings() && Settings.GetSettings<FWindowSettings>().bPauseWithoutFocus && !Window->IsHidden() && !Window->HasFocus();
    return Window->IsMinimized() || bOtherWindow || LSystemLibrary::GetMonotonicNanoseconds() < AwayUntil;
}

void MApplication::SetAway(MApplicationClient& Client, bool bInAway)
{
    if (bAway == bInAway)
    {
        return;
    }
    bAway = bInAway;
    if (bAway)
    {
        // The game goes first, while all that it may save still is as it left it
        Client.OnAway(*this, true);
        GameWorld->SetAway(true);
        Session.SetAway(true);
        Renderer->PrepareAway();
        return;
    }
    Session.SetAway(false);
    GameWorld->SetAway(false);
    Client.OnAway(*this, false);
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
    return Settings.SetAndSave(Name, Value, Layer);
}

TResult<void> MApplication::ResetSetting(FStringView Name, ESettingLayer Layer)
{
    return Settings.ResetAndSave(Name, Layer);
}

TResult<int32> MApplication::LoadScene(FAssetId Scene)
{
    // What only the scene before showed is freed
    AssetLoader->ReleaseUnused();
    Session.GetSubsystem<SRenderAssetsSubsystem>().ReleaseUnused();
    const TResult<FString> SceneFile = AssetRegistry->FindFile(Scene, FWorldAssetTypes::Scene);
    ENGINE_RETURN_IF_ERROR(SceneFile);
    const FString Entities = LSceneLibrary::GetEntitiesDirectory(*AssetRegistry, *AssetRegistry->FindAsset(Scene));
    const TResult<int32> Loaded = LSceneLibrary::Load(*GameWorld, GetComponentTypes(), Entities, &Session.GetSubsystem<SPrefabLibrarySubsystem>(), Jobs.Get());
    if (Loaded.IsOk())
    {
        ApplySceneBackground();
        LLogLibrary::Info(LogApplication, "Loaded the scene {} ({} entities).", LPathLibrary::GetBaseFileName(*SceneFile), *Loaded);
    }
    return Loaded;
}

void MApplication::ApplySceneBackground()
{
    if (const FEntity SceneSettings = LSceneLibrary::FindSettings(*GameWorld); SceneSettings.IsValid())
    {
        Renderer->SetClearColor(SceneSettings.GetComponent<CSceneSettingsComponent>().Background);
    }
}

TResult<const FStructInfo*> MApplication::FindGameSettingsStruct(FAssetId File) const
{
    return LApplicationSettingsLibrary::FindGameSettingsStruct(*AssetRegistry, Registries.GetRegistry<MComponentRegistry>(), File);
}

TResult<void> MApplication::ReadGameSettings(FAssetId File, const FStructInfo& Struct, void* OutValues) const
{
    return LApplicationSettingsLibrary::ReadGameSettings(*AssetRegistry, File, Struct, OutValues);
}

TResult<void> MApplication::WriteGameSettings(FAssetId File, const FStructInfo& Struct, const void* Values) const
{
    return LApplicationSettingsLibrary::WriteGameSettings(*AssetRegistry, File, Struct, Values);
}

void MApplication::AddProjectInputActions()
{
    if (!Desc.InputActions.IsValid())
    {
        return;
    }
    if (const TResult<void> Added = AddInputActions(Desc.InputActions); Added.IsError())
    {
        LLogLibrary::Error(LogApplication, "The project's input actions cannot load: {}", Added.GetError().Message);
    }
}

TResult<void> MApplication::AddInputActions(FAssetId Id)
{
    return Session.GetSubsystem<SInputSubsystem>().AddActions(*AssetRegistry, Id);
}

void MApplication::SavePicture(const FPictureRequest& Picture, TFunction<void(TResult<void>)> OnSaved)
{
    TakePicture(Picture, [Picture, OnSaved = MoveTemp(OnSaved)](TResult<FImage> Taken)
    {
        TResult<void> Saved = Taken.IsOk() ? MFrameCapture::SavePicture(Picture, *Taken) : TResult<void>(Taken.GetError());
        if (Saved.IsOk())
        {
            LLogLibrary::Info(LogApplication, "Saved a picture to '{}'.", Picture.Path);
        }
        else
        {
            LLogLibrary::Error(LogApplication, "{}", Saved.GetError().Message);
        }
        if (OnSaved)
        {
            OnSaved(MoveTemp(Saved));
        }
    });
}

void MApplication::TakePicture(const FPictureRequest& Picture, TFunction<void(TResult<FImage>)> OnTaken)
{
    FrameCapture->AddPicture(Picture, MoveTemp(OnTaken));
}

void MApplication::CancelPictures()
{
    FrameCapture->CancelPictures();
}

void MApplicationClient::OnQuitGame(MApplication& Application, int32 ExitCode)
{
    Application.RequestExit(ExitCode);
}

void MApplication::QuitGame(int32 InExitCode)
{
    if (!GameQuit.IsSet())
    {
        GameQuit = InExitCode;
    }
}

void MApplication::RequestExit(int32 InExitCode)
{
    bExitRequested = true;
    if (ExitCode == 0)
    {
        ExitCode = InExitCode;
    }
}
