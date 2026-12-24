#include "Application/MApplication.h"

#include "Application/Data/FLogSettings.h"
#include "Application/Library/FApplicationCommandLine.h"
#include "Application/Library/FApplicationSettings.h"
#include "Application/MApplicationClient.h"
#include "Assets/Data/FAssetSettings.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Audio/MAudio.h"
#include "Benchmark/MBenchmark.h"
#include "Capture/MFrameCapture.h"
#include "Commands/MCommands.h"
#include "Components/Data/Components.h"
#include "Console/Library/FEngineCommands.h"
#include "Debug/MDebugCategories.h"
#include "DeveloperTools/UI/SDeveloperTools.h"
#include "FileSystem/Library/FPath.h"
#include "Input/MInput.h"
#include "Jobs/MJobSystem.h"
#include "Misc/Library/FTerminal.h"
#include "Modules/MModule.h"
#include "Platform/Data/FWindowSettings.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Platform/MSplash.h"
#include "Platform/MWindow.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/MPostProcesses.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MWorldRenderer.h"
#include "SaveGame/MSaveGames.h"
#include "Scenes/Library/FScene.h"
#include "UI/MUIContext.h"
#include "UI/MUIPanelRegistry.h"
#include "World/FWorldAssetTypes.h"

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
    FTerminal::CloseOwnWindow();
    const FVector2 Size = Application->Window->GetSizeInPixels();
    FLog::Info(LogApplication, "Opened '{}' ({:.0f}x{:.0f}) with the {} video driver.", Desc.Title, Size.X, Size.Y, MWindow::GetVideoDriver());
    return Application;
}

MApplication::MApplication(const FApplicationDesc& InDesc)
    : Desc(InDesc)
{
    // The files come first, so each setting gets its value when it registers
    FApplicationSettings::LoadFiles(Settings, Desc);
    FEngineCommands::Register(*this);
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

    TResult<TUniquePtr<MRenderer>> NewRenderer = MRenderer::Create(*Window, Settings, Desc.bValidation);
    ENGINE_RETURN_IF_ERROR(NewRenderer);
    Renderer = NewRenderer.StealValue();
    ENGINE_RETURN_IF_ERROR(Renderer->AddPostProcesses(Registries.GetRegistry<MPostProcesses>()));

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
        Content.Directory = FPath::Combine(FPlatformPaths::GetExecutableDirectory(), Content.Directory);
    }
    TResult<TUniquePtr<MAssetRegistry>> NewRegistry =
        MAssetRegistry::Create(Desc.ContentDirectory, Registries.GetRegistry<MAssetTypes>(), MoveTemp(ModuleContent), Jobs.Get());
    ENGINE_RETURN_IF_ERROR(NewRegistry);
    AssetRegistry = NewRegistry.StealValue();
    FLog::Info(LogApplication, "Found {} asset(s) in '{}' and the modules.", AssetRegistry->Num(), Desc.ContentDirectory);

    // -Scene=Arena names the startup scene as the asset commands do: by name or path
    FApplicationCommandLine::ResolveStartupScene(Desc, *AssetRegistry);

    // Files changed by other programs, such as an image editor, reload while the program runs
    AssetRegistry->WatchFiles();
    AssetLoader = MakeUnique<MAssetLoader>(*AssetRegistry, Jobs.Get(), Settings.GetSettings<FAssetSettings>());

    // Automated runs keep their saves in memory, so they never change a player's progress
    SaveGames = MakeUnique<MSaveGames>(Desc.IsAutomated() ? FString() : Desc.SaveDirectory);
    StartSession();
    ResetWorld();
    WorldRenderer = MakeUnique<MWorldRenderer>(Session.GetSubsystem<MRenderAssets>(), Session.GetSubsystem<MAssetLoader>(), *Renderer);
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
    FLog::SetMinimumLevel(Settings.GetSettings<FLogSettings>().Level);
    Settings.AddOnStructChanged(this, [this](const FStructInfo& Struct)
    {
        if (&Struct == &FReflection::GetStruct<FLogSettings>())
        {
            FLog::SetMinimumLevel(Settings.GetSettings<FLogSettings>().Level);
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
    Session.Seed(Registries.GetRegistry<MDebugCategories>());

    // Only the developer tools find the panels and the commands, so others add none
    if (Desc.DeveloperTools != EDeveloperTools::None)
    {
        Session.Seed(Registries.GetRegistry<MUIPanelRegistry>());
        Session.Seed(Registries.GetRegistry<MCommands>());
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
    Session.GetSubsystem<MInput>().ListenTo(*Window, MoveTemp(ToolKeys));

    FApplicationSettings::LoadLayouts(Desc, *UIContext);
#if !ENGINE_BUILD_SHIPPING
    DeveloperTools = SDeveloperTools::Create(*this, Desc);
#endif
    UIContext->SetDefaultLayout(Desc.DefaultLayout);
    UIContext->ApplyCommandLine(Desc.CommandLine);
    return Renderer->StartUI();
}

SCommandBar* MApplication::GetCommandBar()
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
    Session.GetSubsystem<MAudio>().StopAll();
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
    // The mesh data of the scene before is freed, unless something still holds it
    AssetLoader->ReleaseUnused();
    const TResult<FString> SceneFile = AssetRegistry->FindFile(Scene, FWorldAssetTypes::Scene);
    ENGINE_RETURN_IF_ERROR(SceneFile);
    const FString Entities = FScene::GetEntitiesDirectory(*AssetRegistry, *AssetRegistry->FindAsset(Scene));
    const TResult<int32> Loaded = FScene::Load(*GameWorld, GetComponentTypes(), Entities, &Session.GetSubsystem<MPrefabLibrary>(), Jobs.Get());
    if (Loaded.IsOk())
    {
        ApplySceneBackground();
        FLog::Info(LogApplication, "Loaded the scene {} ({} entities).", FPath::GetBaseFileName(*SceneFile), *Loaded);
    }
    return Loaded;
}

void MApplication::ApplySceneBackground()
{
    if (const MEntity SceneSettings = FScene::FindSettings(*GameWorld); SceneSettings.IsValid())
    {
        Renderer->SetClearColor(SceneSettings.GetComponent<FSceneSettingsComponent>().Background);
    }
}

TResult<const FStructInfo*> MApplication::FindGameSettingsStruct(FAssetId File) const
{
    return FApplicationSettings::FindGameSettingsStruct(*AssetRegistry, Registries.GetRegistry<MComponentRegistry>(), File);
}

TResult<void> MApplication::ReadGameSettings(FAssetId File, const FStructInfo& Struct, void* OutValues) const
{
    return FApplicationSettings::ReadGameSettings(*AssetRegistry, File, Struct, OutValues);
}

TResult<void> MApplication::WriteGameSettings(FAssetId File, const FStructInfo& Struct, const void* Values) const
{
    return FApplicationSettings::WriteGameSettings(*AssetRegistry, File, Struct, Values);
}

void MApplication::AddProjectInputActions()
{
    if (!Desc.InputActions.IsValid())
    {
        return;
    }
    if (const TResult<void> Added = AddInputActions(Desc.InputActions); Added.IsError())
    {
        FLog::Error(LogApplication, "The project's input actions cannot load: {}", Added.GetError().Message);
    }
}

TResult<void> MApplication::AddInputActions(FAssetId Id)
{
    return Session.GetSubsystem<MInput>().AddActions(*AssetRegistry, Id);
}

void MApplication::SavePicture(const FPictureRequest& Picture, TFunction<void(TResult<void>)> OnSaved)
{
    TakePicture(Picture, [Picture, OnSaved = MoveTemp(OnSaved)](TResult<FImage> Taken)
    {
        TResult<void> Saved = Taken.IsOk() ? MFrameCapture::SavePicture(Picture, *Taken) : TResult<void>(Taken.GetError());
        if (Saved.IsOk())
        {
            FLog::Info(LogApplication, "Saved a picture to '{}'.", Picture.Path);
        }
        else
        {
            FLog::Error(LogApplication, "{}", Saved.GetError().Message);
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
