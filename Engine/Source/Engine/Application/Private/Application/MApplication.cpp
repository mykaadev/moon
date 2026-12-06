#include "UI/Library/FUIStyles.h"
#include "Application/Library/FPhysicsShapes.h"
#include "Application/MApplication.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "Flipbooks/MFlipbooks.h"
#include "Input/Library/FInputActionFile.h"
#include "Input/MFreeCamera.h"
#include "Tweens/MTweens.h"

#include "FileSystem/FileSystemTypes.h"

#include "Jobs/MJobSystem.h"
#include "Rendering/Data/FRenderFrame.h"
#include "Rendering/Library/FRenderFrames.h"

#include "Application/MApplicationClient.h"
#include "DeveloperTools/UI/SDeveloperTools.h"
#include "Rendering/MRenderAssets.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/MAudio.h"
#include "Audio/MSoundPlayer.h"
#include "Benchmark/MBenchmark.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Physics2D/MPhysics2D.h"
#include "Platform/MWindow.h"
#include "Physics3D/MPhysics3D.h"
#include "Terrain/MScatter.h"
#include "Terrain/MTerrain.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Profiling/MTraceRecording.h"
#include "Reflection/Library/FPropertyText.h"
#include "Rendering/Library/FGoldenImages.h"
#include "Rendering/MGoldenProbes.h"
#include "Images/Library/FImageFile.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/UI/STextureOverlay.h"
#include "Rendering/UI/SViewOverlay.h"
#include "SaveGame/MSaveGames.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIPainter.h"
#include "UI/MUIContext.h"
#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Scenes/Library/FScene.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/MWorldRenderer.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>

static constexpr FLogCategory LogApplication{"Application"};

// The longest a saved frame waits past its frame for the assets to load. It is a time, not a
// frame count: frames without a window can be far quicker than a load in a slow build
static constexpr uint64 CaptureWaitNanoseconds = 60'000'000'000;

// The values of the setting log.Level, in the order of ELogLevel
static constexpr FStringView LogLevelNames[] = {"Verbose", "Info", "Warning", "Error"};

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

TResult<void> FApplicationDesc::ApplyCommandLine(const MCommandLine& InCommandLine)
{
    CommandLine = InCommandLine;

    if (InCommandLine.HasFlag("ExitAfterFrames"))
    {
        const TOptional<int64> Frames = InCommandLine.GetInt("ExitAfterFrames");
        if (!Frames.IsSet() || Frames.GetValue() <= 0)
        {
            return MakeError("-ExitAfterFrames needs a positive whole number, for example -ExitAfterFrames=60.");
        }
        ExitAfterFrames = static_cast<uint64>(Frames.GetValue());
    }

    if (const TOptional<FString> Screenshot = InCommandLine.GetValue("Screenshot"))
    {
        if (!ExitAfterFrames.IsSet())
        {
            return MakeError("-Screenshot needs -ExitAfterFrames, which picks the frame to save.");
        }
        ScreenshotPath = Screenshot.GetValue();
    }

    if (const TOptional<FString> Scene = InCommandLine.GetValue("Scene"))
    {
        const TOptional<FAssetId> Id = FAssetId::Parse(Scene.GetValue());
        if (!Id.IsSet())
        {
            return MakeError("-Scene takes the asset id of a scene, such as -Scene=6f1c2a4e-0b7d-4c3e-9a51-2d8e7f60b913.");
        }
        StartupScene = Id.GetValue();
    }

    // A golden-image test picks the scene, the size and the frame; the frame is saved and compared at the end
    if (const TOptional<FString> GoldenFile = InCommandLine.GetValue("Golden"))
    {
        TResult<FGoldenImage> Loaded = FGoldenImages::Load(GoldenFile.GetValue());
        if (Loaded.IsError())
        {
            return Loaded.GetError();
        }
        Golden = Loaded.StealValue();
        StartupScene = Golden->Scene;
        ExitAfterFrames = Golden->Frames;
        WindowWidth = Golden->Width;
        WindowHeight = Golden->Height;
        const TOptional<FString> Output = InCommandLine.GetValue("GoldenOutput");
        GoldenOutputDirectory = Output.IsSet() ? Output.GetValue() : FFileSystem::GetTempDirectory();
    }

    if (InCommandLine.HasFlag("Benchmark"))
    {
        const TOptional<FString> Value = InCommandLine.GetValue("Benchmark");
        const TOptional<double> Seconds = Value.IsSet() && !Value->IsEmpty() ? Value->View().ToDouble() : TOptional<double>(30.0);
        if (!Seconds.IsSet() || Seconds.GetValue() <= 0.0)
        {
            return MakeError("-Benchmark takes the seconds of game time to measure, for example -Benchmark=60.");
        }
        BenchmarkSeconds = static_cast<float>(Seconds.GetValue());
    }
    if (const TOptional<FString> Report = InCommandLine.GetValue("BenchmarkReport"))
    {
        if (!BenchmarkSeconds.IsSet())
        {
            return MakeError("-BenchmarkReport needs -Benchmark.");
        }
        BenchmarkReportPath = Report.GetValue();
    }
    bOffscreen = InCommandLine.HasFlag("Offscreen");
    bValidation = bValidation || InCommandLine.HasFlag("Validation");
    bReadCooked = !InCommandLine.HasFlag("NoCooked") && !Golden.IsSet();

    // -Click=40:1200,300,right;50:600,400;60:700,500,move clicks at those frames, or only moves the
    // mouse there, or presses (down) and lets go (up) apart, so automated runs can open menus, show
    // tooltips and drag
    if (const TOptional<FString> Clicks = InCommandLine.GetValue("Click"))
    {
        if (!ExitAfterFrames.IsSet())
        {
            return MakeError("-Click needs -ExitAfterFrames: it is for automated runs.");
        }
        for (const FString& Click : Clicks->Split(";", true))
        {
            const TArray<FString> FrameAndRest = Click.Split(":", true);
            const TArray<FString> Parts = FrameAndRest.Num() == 2 ? FrameAndRest[1].Split(",", true) : TArray<FString>();
            const TOptional<int64> Frame = FrameAndRest.IsEmpty() ? TOptional<int64>() : FrameAndRest[0].View().ToInt64();
            const TOptional<double> X = Parts.Num() >= 2 ? Parts[0].View().ToDouble() : TOptional<double>();
            const TOptional<double> Y = Parts.Num() >= 2 ? Parts[1].View().ToDouble() : TOptional<double>();
            if (!Frame.IsSet() || !X.IsSet() || !Y.IsSet() || Frame.GetValue() < 0)
            {
                return MakeError("-Click takes frame:x,y, or frame:x,y, then right, move, down or up, separated by ';', such as -Click=40:1200,300,right. '{}' is not one.", Click);
            }
            const FString Kind = Parts.Num() >= 3 ? Parts[2] : FString();
            ScriptedClicks.Add({.Frame = static_cast<uint64>(Frame.GetValue()), .Position = {static_cast<float>(X.GetValue()), static_cast<float>(Y.GetValue())}, .bRight = Kind == "right", .bMoveOnly = Kind == "move", .bPressOnly = Kind == "down", .bReleaseOnly = Kind == "up"});
        }
    }
    return {};
}

void MApplication::RegisterEngineComponents(MComponentRegistry& Types)
{
    MPhysics2D::RegisterComponents(Types);
    MPhysics3D::RegisterComponents(Types);
    MTerrain::RegisterComponents(Types);
    MScatter::RegisterComponents(Types);
    MFlipbooks::RegisterComponents(Types);
    Types.Register<MFreeCamera>();
}

void MApplication::RegisterEngineSubsystems()
{
    MDebugDraw* Debug = nullptr;
#if !ENGINE_BUILD_SHIPPING
    Debug = Session.GetSubsystem<MDebugDraw>();
    FRenderViews::AddViews(*Debug);
#endif
    MPhysics2D::RegisterSubsystem(ComponentTypes, Jobs.Get(), Debug);
    MPhysics3D::RegisterSubsystem(ComponentTypes, Jobs.Get(), &RenderAssets->GetLoader(), Debug);
    MTerrain::RegisterSubsystem(ComponentTypes, Jobs.Get(), &RenderAssets->GetLoader(), Debug);
    MScatter::RegisterSubsystem(ComponentTypes, Settings);
    MFlipbooks::RegisterSubsystem(ComponentTypes, *Flipbooks);
    MTweens::RegisterSubsystem(ComponentTypes);
    MSoundPlayer::RegisterSubsystem(ComponentTypes, *Audio, *AssetRegistry);
}

TResult<TUniquePtr<MApplication>> MApplication::Create(const FApplicationDesc& Desc)
{
    ENGINE_CHECKF(Desc.FixedUpdateRate > 0.0f, "FixedUpdateRate must be positive.");

    TUniquePtr<MApplication> Application(new MApplication(Desc));
    if (const TResult<void> SettingsResult = Application->InitializeSettings(); SettingsResult.IsError())
    {
        return SettingsResult.GetError();
    }

    // From here on, an early return is safe: the destructor releases what exists
    if (Desc.bOffscreen)
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    }
    // Held mouse motion gets the system's mouse speed, so it moves as far as the free cursor would
    SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, "1");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
    {
        return MakeError("Cannot start SDL: {}.", SDL_GetError());
    }
    Application->bPlatformInitialized = true;

    TResult<TUniquePtr<MWindow>> NewWindow = MWindow::Create(Desc.Title, Desc.WindowWidth, Desc.WindowHeight, MRenderer::GetWindowFlags());
    if (NewWindow.IsError())
    {
        return NewWindow.GetError();
    }
    Application->Window = NewWindow.StealValue();

    TResult<TUniquePtr<MRenderer>> NewRenderer = MRenderer::Create(*Application->Window, Application->VSyncSetting.Get(), Desc.bValidation);
    if (NewRenderer.IsError())
    {
        return NewRenderer.GetError();
    }
    Application->Renderer = NewRenderer.StealValue();
    Application->Renderer->SetShadowCache(Application->ShadowCacheSetting.Get());
    Application->Renderer->SetOcclusionCulling(Application->OcclusionCullingSetting.Get());
    Application->Renderer->SetLodError(Application->LodErrorSetting.Get());

    Application->Jobs = MakeUnique<MJobSystem>(MJobSystem::GetDefaultWorkerCount());
    TResult<TUniquePtr<MAssetRegistry>> NewRegistry = MAssetRegistry::Create(Desc.ContentDirectory);
    if (NewRegistry.IsError())
    {
        return NewRegistry.GetError();
    }
    Application->AssetRegistry = NewRegistry.StealValue();
    FLog::Info(LogApplication, "Found {} asset(s) in '{}'.", Application->AssetRegistry->Num(), Desc.ContentDirectory);

    // Files changed by other programs, such as an image editor, reload while the program runs
    Application->AssetRegistry->WatchFiles();
    Application->RenderAssets = TUniquePtr<MRenderAssets>(new MRenderAssets(*Application->AssetRegistry, *Application->Renderer, *Application->Jobs));
    Application->RenderAssets->GetLoader().SetReadCooked(Desc.bReadCooked);
    Application->Flipbooks = MakeUnique<MFlipbookLibrary>(*Application->AssetRegistry);

    // Automated runs keep their saves in memory, so they never change a player's progress
    Application->SaveGames = MakeUnique<MSaveGames>(Desc.IsAutomated() ? FString() : Desc.SaveDirectory);
    Application->Audio = MAudio::Create();
    Application->Audio->SetMasterVolume(Application->VolumeSetting.Get());
    for (int32 Index = 0; Index < Application->BusVolumeSettings.Num(); ++Index)
    {
        Application->Audio->SetBusVolume(MAudio::StandardBuses[Index], Application->BusVolumeSettings[Index].Get());
    }
#if !ENGINE_BUILD_SHIPPING
    MDebugDraw& Debug = Application->Session.AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
#endif
    RegisterEngineComponents(Application->ComponentTypes);
    Application->RegisterEngineSubsystems();
#if !ENGINE_BUILD_SHIPPING
    Debug.SetShownList(Application->DebugShowSetting.Get());
#endif

    // The game's types are known before the first world and before any scene loads
    if (Desc.RegisterComponents != nullptr)
    {
        Desc.RegisterComponents(Application->ComponentTypes);
    }
    Application->Prefabs = MakeUnique<MPrefabLibrary>(*Application->AssetRegistry, Application->ComponentTypes);
    Application->ResetWorld();
    Application->WorldRenderer = MakeUnique<MWorldRenderer>(*Application->RenderAssets, *Application->Renderer);

    if (Desc.GameSettings.IsValid())
    {
        if (const TResult<FString> Found = Application->AssetRegistry->FindSourcePath(Desc.GameSettings, EAssetType::Data); Found.IsError())
        {
            return MakeError("Cannot find the game settings of the project: {}", Found.GetError().Message);
        }
        Application->GameSettings = Desc.GameSettings;
    }

    if (const TResult<void> ImGuiResult = Application->InitializeImGui(); ImGuiResult.IsError())
    {
        return ImGuiResult.GetError();
    }

    const char* const VideoDriver = SDL_GetCurrentVideoDriver();
    FLog::Info(LogApplication, "Opened '{}' ({}x{}) with the {} video driver.",
        Desc.Title, Desc.WindowWidth, Desc.WindowHeight, VideoDriver != nullptr ? VideoDriver : "unknown");

    return Application;
}

MApplication::MApplication(const FApplicationDesc& InDesc)
    : Desc(InDesc)
{
    Input = &Session.AddSubsystem<MInput>(ETickGroup::PrePhysics);
}

TResult<void> MApplication::InitializeSettings()
{
    // The files come first, so each setting gets its value when it registers. A broken file is reported and skipped
    const FString UserFileName = Desc.UserFileName.IsEmpty() ? Desc.Title : Desc.UserFileName;
    const auto LoadFile = [this](ESettingLayer Layer, const FString& Path)
    {
        if (const TResult<void> Loaded = Settings.LoadFile(Layer, Path); Loaded.IsError())
        {
            FLog::Warning(LogApplication, "{} The {} settings are skipped.", Loaded.GetError().Message, MSettings::GetLayerName(Layer));
        }
    };
    if (!Desc.ConfigDirectory.IsEmpty())
    {
        LoadFile(ESettingLayer::Project, FPath::Combine(Desc.ConfigDirectory, "Project.toml"));
        LoadFile(ESettingLayer::Platform, FPath::Combine(Desc.ConfigDirectory, FString::Format("Platforms/{}.toml", SDL_GetPlatform())));
    }
#if !ENGINE_BUILD_SHIPPING
    // Shipping builds never read the user's development settings, and automated runs start from the same values every time
    if (!Desc.IsAutomated())
    {
        if (const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine"); UserData.IsOk())
        {
            LoadFile(ESettingLayer::User, FPath::Combine(UserData.GetValue(), FString::Format("Settings/{}.toml", UserFileName)));
        }
    }
#endif
    Settings.LoadCommandLine(Desc.CommandLine);

    VSyncSetting = Settings.Register<bool>({
                                               .Name = "r.VSync",
                                               .Description = "Wait for the display between frames",
                                               .OnChanged = [this]()
                                               {
                                                   if (Renderer.IsValid())
                                                   {
                                                       Renderer->SetVSync(VSyncSetting.Get());
                                                   }
                                               },
                                           },
        Desc.bVSync);
    ShadowCacheSetting = Settings.Register<bool>({
                                                     .Name = "r.ShadowCache",
                                                     .Description = "Keep the farthest shadow cascade over frames, drawing again only where its casters changed",
                                                     .OnChanged = [this]()
                                                     {
                                                         if (Renderer.IsValid())
                                                         {
                                                             Renderer->SetShadowCache(ShadowCacheSetting.Get());
                                                         }
                                                     },
                                                 },
        true);
    OcclusionCullingSetting = Settings.Register<bool>({
                                                          .Name = "r.OcclusionCulling",
                                                          .Description = "Skip meshes hidden behind what the camera saw last frame, tested against a depth pyramid in a second culling pass",
                                                          .OnChanged = [this]()
                                                          {
                                                              if (Renderer.IsValid())
                                                              {
                                                                  Renderer->SetOcclusionCulling(OcclusionCullingSetting.Get());
                                                              }
                                                          },
                                                      },
        true);
    LodErrorSetting = Settings.Register<float>({
                                                   .Name = "r.LodError",
                                                   .Description = "The most pixels a simpler level of detail may stray from the full mesh on screen; 0 draws only full meshes",
                                                   .OnChanged = [this]()
                                                   {
                                                       if (Renderer.IsValid())
                                                       {
                                                           Renderer->SetLodError(LodErrorSetting.Get());
                                                       }
                                                   },
                                               },
        1.0f);
    // A benchmark measures how fast frames can be made, not the display's rate
    if (Desc.BenchmarkSeconds.IsSet())
    {
        (void)Settings.SetValue("r.VSync", "false", ESettingLayer::CommandLine);
    }
    FixedStepRateSetting = Settings.Register<float>({
                                                        .Name = "p.FixedStepRate",
                                                        .Description = "Fixed simulation steps per second",
                                                        .bReadOnly = true,
                                                    },
        Desc.FixedUpdateRate);
    MaxStepsSetting = Settings.Register<int32>({
                                                   .Name = "p.MaxStepsPerFrame",
                                                   .Description = "The most fixed steps in one frame, to catch up after a slow frame",
                                               },
        Desc.MaxFixedStepsPerFrame);
    LogLevelSetting = Settings.Register<FString>({
                                                     .Name = "log.Level",
                                                     .Description = "The least important log messages that are written",
                                                     .Options = {"Verbose", "Info", "Warning", "Error"},
                                                     .OnChanged = [this]()
                                                     {
                                                         ApplyLogLevel();
                                                     },
                                                 },
        FString(LogLevelNames[static_cast<int32>(FLog::GetMinimumLevel())]));
    TimeScaleSetting = Settings.Register<float>({
                                                    .Name = "p.TimeScale",
                                                    .Description = "Game time for each second of real time: 0.5 is half speed, 0 pauses",
                                                    .bCheat = true,
                                                },
        1.0f);
    DebugShowSetting = Settings.Register<FString>({
                                                      .Name = "debug.Show",
                                                      .Description = "The debug drawing that is on, such as colliders,contacts; the console's show switches it",
                                                      .OnChanged = [this]()
                                                      {
                                                          if (MDebugDraw* const Debug = Session.GetSubsystem<MDebugDraw>())
                                                          {
                                                              Debug->SetShownList(DebugShowSetting.Get());
                                                          }
                                                      },
                                                  },
        FString());
    VolumeSetting = Settings.Register<float>({
                                                 .Name = "audio.Volume",
                                                 .Description = "How loud every sound plays, from 0 (silent) to 1",
                                                 .OnChanged = [this]()
                                                 {
                                                     if (Audio.IsValid())
                                                     {
                                                         Audio->SetMasterVolume(VolumeSetting.Get());
                                                     }
                                                 },
                                             },
        1.0f);

    // The standard buses: music, effects and the UI's sounds, each with its own volume
    for (const FStringView Bus : MAudio::StandardBuses)
    {
        const int32 Index = BusVolumeSettings.Num();
        BusVolumeSettings.Add(Settings.Register<float>({
                                                           .Name = FString::Format("audio.{}Volume", Bus),
                                                           .Description = FString::Format("How loud the sounds of the {} bus play, from 0 (silent) to 1", Bus),
                                                           .OnChanged = [this, Index, Bus]()
                                                           {
                                                               if (Audio.IsValid())
                                                               {
                                                                   Audio->SetBusVolume(Bus, BusVolumeSettings[Index].Get());
                                                               }
                                                           },
                                                       },
            1.0f));
    }
#if !ENGINE_BUILD_SHIPPING
    Console.RegisterCommand({
        .Name = "show",
        .Arguments = "[category | mode | all | none]",
        .Description = "Switch a kind of debug drawing on or off, such as colliders or contacts, or choose a view mode, such as unlit; alone, list them",
        .Run = [this](MConsole& Target, TArrayView<const FString> Arguments)
        {
            MDebugDraw* const Debug = Session.GetSubsystem<MDebugDraw>();
            if (Debug == nullptr)
            {
                return;
            }
            if (Arguments.IsEmpty())
            {
                const FStringView Mode = Debug->GetMode();
                for (const FDebugCategory& Category : Debug->GetCategories())
                {
                    const bool bOn = Category.bMode ? Category.Name.Equals(Mode, ECaseSensitivity::Insensitive) : Debug->IsShown(Category.Name);
                    Target.Print(FString::Format("{} {} ({}, {}){}", bOn ? "on " : "off", Category.Name, Category.Label, Category.Group, Category.bMode ? " [mode]" : ""));
                }
                return;
            }

            // A mode is chosen, never switched off: choosing another, or lit, leaves it. All and none leave the mode as it is
            const FString& Name = Arguments[0];
            const FDebugCategory* const Found = Debug->FindCategory(Name);
            if (Name.Equals("all", ECaseSensitivity::Insensitive) || Name.Equals("none", ECaseSensitivity::Insensitive))
            {
                for (const FDebugCategory& Category : Debug->GetCategories())
                {
                    if (!Category.bMode)
                    {
                        Debug->SetShown(Category.Name, Name.Equals("all", ECaseSensitivity::Insensitive));
                    }
                }
            }
            else if (Found == nullptr)
            {
                Target.Print(FString::Format("No debug drawing is named '{}'. 'show' lists them.", Name), EConsoleTone::Error);
                return;
            }
            else if (Found->bMode)
            {
                Debug->SetShown(Name, true);
                Target.Print(FString::Format("View mode = {}", Debug->GetMode()), EConsoleTone::Success);
                return;
            }
            else
            {
                Debug->SetShown(Name, !Debug->IsShown(Name));
            }
            (void)Settings.SetValue("debug.Show", Debug->GetShownList(), ESettingLayer::Console);
            Target.Print(FString::Format("debug.Show = {}", Debug->GetShownList().IsEmpty() ? FString("(none)") : Debug->GetShownList()), EConsoleTone::Success);
        },
    });
    Console.RegisterCommand({
        .Name = "camera",
        .Arguments = "[name]",
        .Description = "View the world through the camera with this name; alone, list the cameras",
        .bCheat = true,
        .Run = [this](MConsole& Target, TArrayView<const FString> Arguments)
        {
            MWorld& World = *GameWorld;
            const MEntity Viewed = World.FindViewCamera();
            int32 Highest = 0;
            const bool bList = Arguments.IsEmpty();
            World.Each<FCameraComponent>([&Target, &Highest, Viewed, bList](MEntity Entity, const FCameraComponent& Camera)
            {
                Highest = FMath::Max(Highest, Camera.Priority);
                if (bList)
                {
                    Target.Print(FString::Format("{} {} (priority {}{})", Entity == Viewed ? "view" : "    ", Entity.GetName(), Camera.Priority, Camera.bActive ? "" : ", off"));
                }
            });
            if (Arguments.IsEmpty())
            {
                return;
            }
            TArray<FString> Words;
            for (const FString& Word : Arguments)
            {
                Words.Add(Word);
            }
            const FString Name = FString::Join(Words, " ");
            const MEntity Chosen = World.Find(Name);
            if (!Chosen.IsValid() || !Chosen.Has<FCameraComponent>())
            {
                Target.Print(FString::Format("No camera is named '{}'. 'camera' lists them.", Name), EConsoleTone::Error);
                return;
            }

            // The active camera with the highest priority is the view, so the chosen one goes above the others
            FCameraComponent& Camera = Chosen.Edit<FCameraComponent>();
            Camera.bActive = true;
            if (Chosen != Viewed)
            {
                Camera.Priority = Highest + 1;
            }
            Target.Print(FString::Format("Viewing the world through '{}'.", Name), EConsoleTone::Success);
        },
    });
#endif
    Console.RegisterCommand({
        .Name = "slomo",
        .Arguments = "<scale>",
        .Description = "Set p.TimeScale: 0.5 is half speed, 1 is normal",
        .bCheat = true,
        .Run = [this](MConsole& Target, TArrayView<const FString> Arguments)
        {
            const FString Scale = Arguments.IsEmpty() ? FString("1") : Arguments[0];
            if (const TResult<void> Set = Settings.SetValue("p.TimeScale", Scale, ESettingLayer::Console); Set.IsError())
            {
                Target.Print(Set.GetError().Message, EConsoleTone::Error);
                return;
            }
            Target.Print(FString::Format("p.TimeScale = {}", TimeScaleSetting.Get()), EConsoleTone::Success);
        },
    });

    // A setting's first value does not run OnChanged, so the log level is applied here
    if (Settings.FindSetting("log.Level")->Source != ESettingLayer::Default)
    {
        ApplyLogLevel();
    }
    if (FixedStepRateSetting.Get() <= 0.0f)
    {
        return MakeError("p.FixedStepRate must be above 0, not {}.", FixedStepRateSetting.Get());
    }
    return {};
}

void MApplication::ApplyLogLevel()
{
    for (int32 Index = 0; Index < static_cast<int32>(std::size(LogLevelNames)); ++Index)
    {
        if (LogLevelSetting.Get() == LogLevelNames[Index])
        {
            FLog::SetMinimumLevel(static_cast<ELogLevel>(Index));
        }
    }
}

MApplication::~MApplication()
{
    // The world first, while the engine objects its systems may use still exist. After Run,
    // it is already empty: the game's own world ended at the end of Run
    GameWorld.Reset();
    WorldRenderer.Reset();
    Audio.Reset();
    ShutdownImGui();
    RenderAssets.Reset();
    Renderer.Reset();
    Window.Reset();
    if (bPlatformInitialized)
    {
        Input->CloseGamepad();
        SDL_Quit();
    }
}

int32 MApplication::Run(MApplicationClient& Client)
{
    // A benchmark measures after two seconds of warm-up, while the assets load; the game reads it in OnStart
    if (Desc.BenchmarkSeconds.IsSet())
    {
        const float Rate = FixedStepRateSetting.Get();
        Benchmark = MakeUnique<MBenchmark>(static_cast<int32>(FMath::Ceil(Desc.BenchmarkSeconds.GetValue() * Rate)), static_cast<int32>(2.0f * Rate));
        FLog::Info(LogApplication, "Benchmark: measuring {} seconds of game time.", Desc.BenchmarkSeconds.GetValue());
    }

    // The startup scene's entities are there when the game starts
    if (Desc.StartupScene.IsValid())
    {
        if (const TResult<int32> Loaded = LoadScene(Desc.StartupScene); Loaded.IsError())
        {
            FLog::Error(LogApplication, "The startup scene cannot load: {}", Loaded.GetError().Message);
        }
    }
    Client.OnStart(*this);

    // -Exec="stat fps;show colliders" runs console commands once the game has registered its own, after a golden-image test's
    TArray<FString> StartCommands;
    if (Desc.Golden.IsSet())
    {
        StartCommands.Append(Desc.Golden->Exec.Split(";", true));
        if (!Desc.Golden->Probes.IsEmpty())
        {
            GoldenProbes = MakeUnique<MGoldenProbes>(Desc.Golden.GetValue());
        }
    }
    if (const TOptional<FString> Commands = Desc.CommandLine.GetValue("Exec"))
    {
        StartCommands.Append(Commands->Split(";", true));
    }
    for (const FString& Command : StartCommands)
    {
        Console.Execute(Command);
        FLog::Info(LogApplication, "-Exec: {}", Console.GetLines()[Console.GetLines().Num() - 1].Text);
    }

    uint64 PreviousTime = SDL_GetTicksNS();
    RunStartNanoseconds = PreviousTime;
    while (!bExitRequested)
    {
        ENGINE_TRACE_FRAME();
        const uint64 FrameStart = SDL_GetTicksNS();
        Input->BeginFrame();
        {
            ENGINE_TRACE_SCOPE("PollEvents");
            PollEvents();
            ApplyScriptedClicks();
        }
        // After the events, so switching the mouse mode drops no motion this frame has already read
        UpdateMouseCapture();

        // Closing the window asks the client first, which may keep running to ask about unsaved work
        if (bCloseRequested)
        {
            bCloseRequested = false;
            if (Client.OnCloseRequested(*this))
            {
                RequestExit();
            }
        }
        if (bExitRequested)
        {
            break;
        }

        // A minimized window shows nothing, so wait instead of spinning
        if (Window->IsMinimized())
        {
            SDL_Delay(10);
            PreviousTime = SDL_GetTicksNS();
            continue;
        }

        const uint64 CurrentTime = SDL_GetTicksNS();
        // A benchmark or a golden-image test moves the game and the drawing on by one fixed step every frame, so every machine plays the same run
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

        // Actions follow real time, so holding a key for half a second takes half a second at any p.TimeScale
        Input->UpdateActions(DeltaTime);

        // Game time follows p.TimeScale; the frame rate above and the tools use real time
        const float GameDeltaTime = DeltaTime * FMath::Clamp(TimeScaleSetting.Get(), 0.0f, 10.0f);
        BeginImGuiFrame();
        const uint64 StepsStart = SDL_GetTicksNS();
        RunFixedSteps(Client, GameDeltaTime);
        const uint64 UpdateStart = SDL_GetTicksNS();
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
        const uint64 RenderStart = SDL_GetTicksNS();
        {
            ENGINE_TRACE_SCOPE("Render");
            // Each cache drops or reloads the assets whose files changed
            AssetRegistry->PollChanges();
            RenderAssets->Update();
            Audio->ForgetChanged(*AssetRegistry);
            Flipbooks->ForgetChanged();

            // Changed prefab or scene files: the next instances read them fresh
            for (const FFileChange& Change : AssetRegistry->GetChangedFiles())
            {
                if (Change.Path.EndsWith(".toml") || Change.Path.EndsWith(".prefab") || Change.Path.EndsWith(".scene"))
                {
                    Prefabs->Forget();
                    break;
                }
            }
            Renderer->BeginFrame(DeltaTime);
            if (Desc.bDrawWorld)
            {
                // The game fills the window's central area: what the menu bar and the docked panels leave free
                const ImVec2 PixelScale = ImGui::GetIO().DisplayFramebufferScale;
                const FVector2 GamePosition = SUI::GetCentralPosition();
                const FVector2 GameSize = SUI::GetCentralSize();
                Renderer->SetViewport({GamePosition.X * PixelScale.x, GamePosition.Y * PixelScale.y}, {GameSize.X * PixelScale.x, GameSize.Y * PixelScale.y});
                // The world's frame as plain data, then drawing reads only that
                const MDebugDraw* const Debug = Session.GetSubsystem<MDebugDraw>();
                FRenderFrame Frame = FRenderFrames::Build(*GameWorld, GetFixedStepAlpha(), Debug);
                if (Debug != nullptr)
                {
                    FPhysicsShapes::AddToFrame(*Debug, *GameWorld, GetFixedStepAlpha(), Frame);
                }
                FRenderViews::FreezeCulling(Debug, *GameWorld, {GameSize.X * PixelScale.x, GameSize.Y * PixelScale.y}, Frame.Scene, FrozenCulling);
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
                MWorldRenderer::DrawDebugTexts(Frame.DebugShapes, View, Painter, UIContext->GetToolFont(EUIFont::MonoSmall));
                Client.OnDrawUI(Painter, View);

                // The view's legend and probe over the game's own UI, so its hints never hide them
                DrawViewTools(Painter, GamePosition, {PixelScale.x, PixelScale.y});

                // A golden run's own probes, asked after the view's, so theirs are the ones read
                if (GoldenProbes.IsValid())
                {
                    GoldenProbes->Read(*Renderer);
                }
            }
            else
            {
                Client.OnRenderBackground(*Renderer);
                Client.OnRender(*Renderer);
                SUIPainter Painter(FVector2::Zero(), {ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y}, EUIPainterLayer::BehindPanels);
                Client.OnDrawUI(Painter, {});
            }
        }
        {
            ENGINE_TRACE_SCOPE("UI");
            RenderImGui();
        }

        ++FrameCount;
        bool bLastFrame = Desc.ExitAfterFrames.IsSet() && FrameCount >= Desc.ExitAfterFrames.GetValue();

        // A saved frame waits for the assets, up to some frames more, so it is the same on every run
        if (bLastFrame && Desc.CapturesLastFrame() && RenderAssets->IsLoading())
        {
            const uint64 Now = SDL_GetTicksNS();
            if (CaptureWaitStartNanoseconds == 0)
            {
                CaptureWaitStartNanoseconds = Now;
            }
            if (Now - CaptureWaitStartNanoseconds < CaptureWaitNanoseconds)
            {
                bLastFrame = false;
            }
            else
            {
                FLog::Warning(LogApplication, "The assets still load after {} seconds; the frame is saved without them.", CaptureWaitNanoseconds / 1'000'000'000);
            }
        }
        if (bLastFrame && CaptureWaitStartNanoseconds != 0)
        {
            FLog::Info(LogApplication, "The saved frame waited {:.2f} seconds for the assets to load.", static_cast<double>(SDL_GetTicksNS() - CaptureWaitStartNanoseconds) / 1e9);
        }
        if (bLastFrame && GoldenProbes.IsValid())
        {
            // The picture is captured once; then the probes are read, each a frame or two after it is asked for
            if (!GoldenProbes->HasStarted())
            {
                CaptureLastFrame();
            }
            const EGoldenProbes Probes = GoldenProbes->Update(FrameCount);
            bLastFrame = Probes != EGoldenProbes::Reading;
            if (Probes == EGoldenProbes::Failed)
            {
                RequestExit(1);
            }
        }
        else if (bLastFrame && Desc.CapturesLastFrame())
        {
            CaptureLastFrame();
        }

        const uint64 PresentStart = SDL_GetTicksNS();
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
            const uint64 FrameEnd = SDL_GetTicksNS();
            Benchmark->AddPhase(EBenchmarkPhase::Frame, FrameEnd - FrameStart);
            Benchmark->AddPhase(EBenchmarkPhase::FixedSteps, UpdateStart - StepsStart);
            Benchmark->AddPhase(EBenchmarkPhase::Update, RenderStart - UpdateStart);
            Benchmark->AddPhase(EBenchmarkPhase::Render, PresentStart - RenderStart);
            Benchmark->AddPhase(EBenchmarkPhase::Present, FrameEnd - PresentStart);
            Benchmark->EndFrame(GameWorld->GetEntityCount(), Audio->GetPlayingCount());
            if (Benchmark->IsDone())
            {
                FinishBenchmark();
                RequestExit();
            }
        }
    }

    Client.OnShutdown(*this);

    // The game's world ends while the client still exists: its behaviors may
    // use the client, which the program destroys before the application. An empty world
    // takes its place until the application goes
    ResetWorld();
    FLog::Info(LogApplication, "Exiting after {} frames.", FrameCount);
    return ExitCode;
}

void MApplication::CaptureLastFrame()
{
    const TResult<FImage> Captured = Renderer->CaptureFrame();
    if (Captured.IsError())
    {
        FLog::Error(LogApplication, "{}", Captured.GetError().Message);
        RequestExit(1);
        return;
    }
    if (!Desc.ScreenshotPath.IsEmpty())
    {
        if (const TResult<void> Saved = FImageFile::SavePng(Desc.ScreenshotPath, Captured.GetValue()); Saved.IsError())
        {
            FLog::Error(LogApplication, "{}", Saved.GetError().Message);
            RequestExit(1);
        }
        else
        {
            FLog::Info(LogApplication, "Saved the last frame to '{}'.", Desc.ScreenshotPath);
        }
    }
    if (!Desc.Golden.IsSet())
    {
        return;
    }

    // The captured frame is kept beside the difference, so a changed look can be accepted by copying it over the stored picture
    const FGoldenImage& Golden = Desc.Golden.GetValue();
    const FString ActualPath = FPath::Combine(Desc.GoldenOutputDirectory, FString::Format("{}.actual.png", Golden.Name));
    const FString DifferencePath = FPath::Combine(Desc.GoldenOutputDirectory, FString::Format("{}.difference.png", Golden.Name));
    (void)FFileSystem::CreateDirectories(Desc.GoldenOutputDirectory);
    if (const TResult<void> Saved = FImageFile::SavePng(ActualPath, Captured.GetValue()); Saved.IsError())
    {
        FLog::Error(LogApplication, "{}", Saved.GetError().Message);
    }
    const TResult<FImage> Reference = FImageFile::Load(Golden.ReferencePath);
    if (Reference.IsError())
    {
        FLog::Error(LogApplication, "Golden image {}: there is no stored picture at '{}'. The frame is at '{}'; copy it there to accept it.", Golden.Name, Golden.ReferencePath, ActualPath);
        RequestExit(1);
        return;
    }
    const TResult<FImageComparison> Comparison = FGoldenImages::Compare(Captured.GetValue(), Reference.GetValue(), Golden.Tolerance, Golden.MaxDifferentPercent);
    if (Comparison.IsError())
    {
        FLog::Error(LogApplication, "Golden image {}: {}", Golden.Name, Comparison.GetError().Message);
        RequestExit(1);
        return;
    }
    if (Comparison->bMatches)
    {
        FLog::Info(LogApplication, "Golden image {} matches: {:.3f}% of the pixels differ, at most by {}.", Golden.Name, Comparison->DifferentPercent, Comparison->LargestDifference);
        return;
    }
    (void)FImageFile::SavePng(DifferencePath, Comparison->Difference);
    FLog::Error(LogApplication, "Golden image {} does not match: {:.3f}% of the pixels differ, more than {}%, at most by {}. The frame is at '{}' and the difference at '{}'.", Golden.Name,
        Comparison->DifferentPercent, Golden.MaxDifferentPercent, Comparison->LargestDifference, ActualPath, DifferencePath);
    RequestExit(1);
}

void MApplication::DrawViewTools(const SUIPainter& Painter, FVector2 Position, FVector2 PixelScale)
{
#if !ENGINE_BUILD_SHIPPING
    const MDebugDraw* const Debug = Session.GetSubsystem<MDebugDraw>();
    if (Debug == nullptr)
    {
        return;
    }
    const FUIFont Font = UIContext->GetToolFont(EUIFont::MonoSmall);
    if (const FDebugCategory* const Mode = Debug->FindCategory(Debug->GetMode()))
    {
        SViewOverlay::DrawLegend(Painter, Font, *Mode);
    }
    STextureOverlay::DrawIfShown(Painter, Font, *Debug, *Renderer);

    // The probe reads the pixel under the mouse, in the modes that keep the scene's light; its reading comes back a frame or two later
    if (Debug->IsShown(FRenderViews::ProbeCategory))
    {
        const ImVec2 Mouse = ImGui::GetIO().MousePos;
        const FVector2 Local{Mouse.x - Position.X, Mouse.y - Position.Y};
        const FVector2 Size = Painter.GetSize();
        if (Local.X >= 0.0f && Local.Y >= 0.0f && Local.X < Size.X && Local.Y < Size.Y)
        {
            if (!FRenderViews::HasSceneLight(FRenderViews::FindMode(Debug->GetMode())))
            {
                SViewOverlay::DrawProbe(Painter, Font, Local, {});
                return;
            }
            Renderer->RequestLightProbe({Local.X * PixelScale.X, Local.Y * PixelScale.Y});
            if (const TOptional<FLightProbe> Probe = Renderer->GetLightProbe(); Probe.IsSet())
            {
                SViewOverlay::DrawProbe(Painter, Font, Local, Probe);
            }
        }
    }
#else
    (void)Painter;
    (void)Position;
    (void)PixelScale;
#endif
}

void MApplication::ResetWorld()
{
    // The sounds of the old world end with it
    Audio->StopAll();
    GameWorld = MWorld::Create(&ComponentTypes);
    GameWorld->SetSession(&Session);
    if (MSoundPlayer* const Sounds = GameWorld->GetSubsystem<MSoundPlayer>())
    {
        Sounds->SetPaused(!bWorldRunning);
    }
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
    if (!GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    const TResult<FString> File = AssetRegistry->FindSourcePath(GameSettings, EAssetType::Data);
    if (File.IsError())
    {
        return File.GetError();
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(File.GetValue());
    if (Text.IsError())
    {
        return Text.GetError();
    }

    TArray<FString> Unknown;
    if (const TResult<void> Read = FPropertyText::ReadDocument(Struct, OutValues, Text.GetValue(), MComponentRegistry::GetKey(Struct), &Unknown); Read.IsError())
    {
        return MakeError("Cannot read the game settings '{}': {}", File.GetValue(), Read.GetError().Message);
    }
    for (const FString& UnknownKey : Unknown)
    {
        FLog::Warning(LogApplication, "The game settings '{}' have '{}', which {} does not have. The value is ignored; check its spelling.", File.GetValue(), UnknownKey, Struct.DisplayName);
    }
    return {};
}

double MApplication::GetRunSeconds() const
{
    return static_cast<double>(SDL_GetTicksNS() - RunStartNanoseconds) / 1.0e9;
}

void MApplication::RequestExit(int32 InExitCode)
{
    bExitRequested = true;
    if (ExitCode == 0)
    {
        ExitCode = InExitCode;
    }
}

void MApplication::PollEvents()
{
    const ImGuiIO& ImGuiInput = ImGui::GetIO();

    SDL_Event Event;
    while (SDL_PollEvent(&Event))
    {
        // While the mouse is held its cursor stands still for the UI, so a drag stays on what it began on
        if (!bMouseRelative || Event.type != SDL_EVENT_MOUSE_MOTION)
        {
            ImGui_ImplSDL3_ProcessEvent(&Event);
        }

        switch (Event.type)
        {
        case SDL_EVENT_QUIT:
            bCloseRequested = true;
            break;

        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            // Keys typed into an ImGui text field do not reach gameplay, except the keys of the
            // developer tools, which close what took the keyboard. Key repeat of the operating
            // system is ignored, because gameplay wants the physical state
            if (!Event.key.repeat && (!ImGuiInput.WantCaptureKeyboard || !Event.key.down || IsToolKey(static_cast<uint32>(Event.key.scancode))))
            {
                Input->OnKeyEvent(static_cast<uint32>(Event.key.scancode), Event.key.down);
            }
            break;

        case SDL_EVENT_MOUSE_MOTION:
            Input->OnMouseMotion({Event.motion.xrel, Event.motion.yrel});
            break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            // Clicks on the tools' panels do not reach gameplay; releases always do
            if (!ImGuiInput.WantCaptureMouse || !Event.button.down)
            {
                Input->OnMouseButtonEvent(Event.button.button, Event.button.down);
            }
            break;

        case SDL_EVENT_GAMEPAD_ADDED:
            Input->OnGamepadAdded(static_cast<uint32>(Event.gdevice.which));
            break;

        case SDL_EVENT_GAMEPAD_REMOVED:
            Input->OnGamepadRemoved(static_cast<uint32>(Event.gdevice.which));
            break;

        case SDL_EVENT_WINDOW_FOCUS_LOST:
            // Keys and buttons released while another window has focus never send an event
            Input->ReleaseAll();
            break;

        default:
            break;
        }
    }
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

void MApplication::UpdateMouseCapture()
{
    const bool bCapture = Input->IsMouseCaptured();
    if (bCapture == bMouseRelative || !Window.IsValid())
    {
        return;
    }

    // While the mouse is held, moving the cursor only stores where it is; the platform layer puts the cursor there as the
    // hold ends, so the stored place must be set before letting go
    if (bCapture)
    {
        SDL_GetMouseState(&MouseCapturePlace.X, &MouseCapturePlace.Y);
    }
    else
    {
        SDL_WarpMouseInWindow(Window->GetPlatformHandle(), MouseCapturePlace.X, MouseCapturePlace.Y);
    }
    if (!SDL_SetWindowRelativeMouseMode(Window->GetPlatformHandle(), bCapture))
    {
        FLog::Verbose(LogApplication, "The window cannot hold the mouse: {}", SDL_GetError());
    }
    bMouseRelative = bCapture;
}

bool MApplication::IsToolKey(uint32 Scancode) const
{
    const TOptional<EKey> Key = MInput::FindKey(Scancode);
    return Key.IsSet() && (Key == Desc.DeveloperKey || Key == Desc.ConsoleKey);
}

void MApplication::RunFixedSteps(MApplicationClient& Client, float DeltaTime)
{
    const float FixedDeltaTime = GetFixedDeltaTime();
    FixedStepAccumulator += DeltaTime;

    int32 Steps = 0;
    while (FixedStepAccumulator >= FixedDeltaTime && Steps < FMath::Max(MaxStepsSetting.Get(), 1))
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

TResult<void> MApplication::InitializeImGui()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    bImGuiInitialized = true;

    ImGuiIO& Io = ImGui::GetIO();
    Io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    Io.IniFilename = nullptr;

    // The UI layer brings the fonts and the style, scaled by the display's content scale so that
    // the UI has the same physical size everywhere. The UI works in window coordinates, and the
    // renderer already turns those into pixels on a high-density display, so the pixel density
    // is taken out of the display scale; otherwise it would count twice
    const float PixelDensity = FMath::Max(SDL_GetWindowPixelDensity(Window->GetPlatformHandle()), 1.0f);
    const float DisplayScale = FMath::Max(SDL_GetWindowDisplayScale(Window->GetPlatformHandle()) / PixelDensity, 1.0f);
    TResult<TUniquePtr<MUIContext>> NewUIContext = MUIContext::Create(Settings, DisplayScale);
    if (NewUIContext.IsError())
    {
        return NewUIContext.GetError();
    }
    UIContext = NewUIContext.StealValue();

    // Which panels are open is kept per user; automated runs start from the defaults and keep nothing
    if (!Desc.IsAutomated())
    {
        const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
        const FString UserFileName = Desc.UserFileName.IsEmpty() ? Desc.Title : Desc.UserFileName;
        const TResult<void> Loaded = UserData.IsOk() ? UIContext->SetSettingsFile(FPath::Combine(UserData.GetValue(), FString::Format("Layouts/{}.toml", UserFileName))) : TResult<void>(UserData.GetError());
        if (Loaded.IsError())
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

    // -Layout=Debug shows the panels with that layout
    if (const TOptional<FString> Layout = Desc.CommandLine.GetValue("Layout"))
    {
        UIContext->ApplyLayout(Layout.GetValue());
        UIContext->SetPanelsVisible(true);
    }

    // -ShowPanels=Debug.Insights,MyGame.Player shows the panels with those open and in front
    if (const TOptional<FString> Shown = Desc.CommandLine.GetValue("ShowPanels"))
    {
        FUIPanelState State;
        State.Open = Shown.GetValue().Split(",", true);
        UIContext->GetPanels().LoadState(State);
        for (const FString& Id : State.Open)
        {
            UIContext->FocusPanel(Id);
        }
        UIContext->SetPanelsVisible(true);
    }

    if (!ImGui_ImplSDL3_InitForVulkan(Window->GetPlatformHandle()))
    {
        return MakeError("Cannot start the ImGui platform backend.");
    }
    return Renderer->StartUI();
}

void MApplication::ShutdownImGui()
{
    if (!bImGuiInitialized)
    {
        return;
    }
#if !ENGINE_BUILD_SHIPPING
    if (DeveloperTools.IsValid())
    {
        DeveloperTools->Stop();
        DeveloperTools.Reset();
    }
#endif
    UIContext.Reset();
    if (Renderer.IsValid())
    {
        Renderer->StopUI();
    }
    if (ImGui::GetIO().BackendPlatformUserData != nullptr)
    {
        ImGui_ImplSDL3_Shutdown();
    }
    ImGui::DestroyContext();
    bImGuiInitialized = false;
}

void MApplication::ApplyScriptedClicks()
{
    ImGuiIO& UIInput = ImGui::GetIO();
    for (const FApplicationDesc::FScriptedClick& Click : Desc.ScriptedClicks)
    {
        // The mouse arrives a frame before it presses, as a hand's would, so widgets that wait a frame for the hover take the click
        const ImGuiMouseButton Button = Click.bRight ? ImGuiMouseButton_Right : ImGuiMouseButton_Left;
        if (Click.bMoveOnly || Click.bPressOnly || Click.bReleaseOnly)
        {
            // Only at its frame: the move, and the press or the release
            if (Click.Frame == FrameCount)
            {
                UIInput.AddMousePosEvent(Click.Position.X, Click.Position.Y);
                if (Click.bPressOnly || Click.bReleaseOnly)
                {
                    UIInput.AddMouseButtonEvent(ImGuiMouseButton_Left, Click.bPressOnly);
                }
            }
        }
        else if (Click.Frame == FrameCount + 1)
        {
            UIInput.AddMousePosEvent(Click.Position.X, Click.Position.Y);
        }
        else if (Click.Frame == FrameCount)
        {
            UIInput.AddMousePosEvent(Click.Position.X, Click.Position.Y);
            UIInput.AddMouseButtonEvent(Button, true);
        }
        else if (Click.Frame + 1 == FrameCount)
        {
            UIInput.AddMouseButtonEvent(Button, false);
        }
    }
}

void MApplication::BeginImGuiFrame()
{
    Renderer->NewUIFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
}

void MApplication::RenderImGui()
{
    UIContext->DrawOverlays();
    ImGui::Render();
    Renderer->RenderUI(ImGui::GetDrawData());
}

void MApplication::FinishBenchmark()
{
#if ENGINE_BUILD_DEBUG
    static constexpr FStringView Build = "Debug";
#elif ENGINE_BUILD_DEVELOPMENT
    static constexpr FStringView Build = "Development";
#else
    static constexpr FStringView Build = "Shipping";
#endif
    FLog::Info(LogApplication, "Benchmark: {}", Benchmark->GetSummary());

    // Without a file named, the report goes among the user's benchmarks, named after the program and the time
    FString Path = Desc.BenchmarkReportPath;
    if (Path.IsEmpty())
    {
        const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
        if (UserData.IsError())
        {
            FLog::Error(LogApplication, "The benchmark report cannot be written: {}", UserData.GetError().Message);
            return;
        }
        SDL_Time Now = 0;
        SDL_DateTime Date{};
        if (!SDL_GetCurrentTime(&Now) || !SDL_TimeToDateTime(Now, &Date, true))
        {
            Date = SDL_DateTime{};
        }
        Path = FPath::Combine(UserData.GetValue(), FString::Format("Benchmarks/{} {:04}-{:02}-{:02} {:02}-{:02}-{:02}.toml", Desc.Title, Date.year, Date.month, Date.day, Date.hour, Date.minute, Date.second));
    }
    if (const TResult<void> Created = FFileSystem::CreateDirectories(FPath::GetDirectory(Path)); Created.IsError())
    {
        FLog::Error(LogApplication, "The benchmark report cannot be written: {}", Created.GetError().Message);
        return;
    }
    if (const TResult<void> Written = FFileSystem::WriteTextFile(Path, Benchmark->WriteReport(Desc.Title, Build)); Written.IsError())
    {
        FLog::Error(LogApplication, "The benchmark report cannot be written: {}", Written.GetError().Message);
        return;
    }
    FLog::Info(LogApplication, "Benchmark: the report is in '{}'.", Path);

#if !ENGINE_BUILD_SHIPPING
    // The last frames as a trace beside it, for Insights
    const FString TracePath = FPath::Combine(FPath::GetDirectory(Path), FString::Format("{}.{}", FPath::GetBaseFileName(Path), MTraceRecording::FileExtension));
    if (const TResult<void> Saved = MTraceRecording::Capture().Save(TracePath); Saved.IsError())
    {
        FLog::Warning(LogApplication, "The benchmark trace cannot be saved: {}", Saved.GetError().Message);
    }
    else
    {
        FLog::Info(LogApplication, "Benchmark: the trace of its last frames is in '{}'.", TracePath);
    }
#endif
}
