#include "Application/Library/FApplicationSettings.h"

#include "Application/Data/FApplicationDesc.h"
#include "Application/Data/FEngineSettings.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/MAudio.h"
#include "Components/MComponentRegistry.h"
#include "Debug/MDebugDraw.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Reflection/Library/FPropertyText.h"
#include "Rendering/MRenderer.h"
#include "Settings/MSettings.h"
#include "UI/MUIContext.h"
#include "World/MSession.h"

static constexpr FLogCategory LogApplication{"Application"};

// The values of the setting log.Level, in the order of ELogLevel
static constexpr FStringView LogLevelNames[] = {"Verbose", "Info", "Warning", "Error"};

void FApplicationSettings::LoadFiles(MSettings& Settings, const FApplicationDesc& Desc)
{
    const auto LoadFile = [&Settings](ESettingLayer Layer, const FString& Path)
    {
        if (const TResult<void> Loaded = Settings.LoadFile(Layer, Path); Loaded.IsError())
        {
            FLog::Warning(LogApplication, "{} The {} settings are skipped.", Loaded.GetError().Message, MSettings::GetLayerName(Layer));
        }
    };
    if (!Desc.ConfigDirectory.IsEmpty())
    {
        LoadFile(ESettingLayer::Project, FPath::Combine(Desc.ConfigDirectory, "Project.toml"));
        LoadFile(ESettingLayer::Platform, FPath::Combine(Desc.ConfigDirectory, FString::Format("Platforms/{}.toml", FPlatformPaths::GetPlatformName())));
    }
#if !ENGINE_BUILD_SHIPPING
    // Shipping builds never read the user's development settings, and automated runs start from the same values every time
    if (!Desc.IsAutomated())
    {
        if (const TResult<FString> UserFile = GetUserFile(Desc, "Settings"); UserFile.IsOk())
        {
            LoadFile(ESettingLayer::User, UserFile.GetValue());
        }
    }
#endif
    Settings.LoadCommandLine(Desc.CommandLine);
}

void FApplicationSettings::Register(MSettings& Settings, const FApplicationDesc& Desc, FEngineSettings& Out, const TUniquePtr<MRenderer>& Renderer, const TUniquePtr<MAudio>& Audio, MSession& Session)
{
    const TFunction<void()> OnRendererChanged = [&Out, &Renderer]()
    {
        if (Renderer.IsValid())
        {
            ApplyToRenderer(Out, *Renderer);
        }
    };
    const TFunction<void()> OnAudioChanged = [&Out, &Audio]()
    {
        if (Audio.IsValid())
        {
            ApplyToAudio(Out, *Audio);
        }
    };
    const TFunction<void()> OnDebugShowChanged = [&Out, &Session]()
    {
        if (MDebugDraw* const Debug = Session.GetSubsystem<MDebugDraw>())
        {
            Debug->SetShownList(Out.DebugShow.Get());
        }
    };
    Out.VSync = Settings.Register<bool>({.Name = "r.VSync", .Description = "Wait for the display between frames", .OnChanged = OnRendererChanged}, Desc.bVSync);
    Out.ShadowCache = Settings.Register<bool>({.Name = "r.ShadowCache", .Description = "Keep the farthest shadow cascade over frames, drawing again only where its casters changed", .OnChanged = OnRendererChanged}, true);
    Out.OcclusionCulling = Settings.Register<bool>({.Name = "r.OcclusionCulling", .Description = "Skip meshes hidden behind what the camera saw last frame, tested against a depth pyramid in a second culling pass", .OnChanged = OnRendererChanged}, true);
    Out.LodError = Settings.Register<float>({.Name = "r.LodError", .Description = "The most pixels a simpler level of detail may stray from the full mesh on screen; 0 draws only full meshes", .OnChanged = OnRendererChanged}, 1.0f);

    // A benchmark measures how fast frames can be made, not the display's rate
    if (Desc.BenchmarkSeconds.IsSet())
    {
        (void)Settings.SetValue("r.VSync", "false", ESettingLayer::CommandLine);
    }
    Out.FixedStepRate = Settings.Register<float>({.Name = "p.FixedStepRate", .Description = "Fixed simulation steps per second", .bReadOnly = true}, Desc.FixedUpdateRate);
    Out.MaxSteps = Settings.Register<int32>({.Name = "p.MaxStepsPerFrame", .Description = "The most fixed steps in one frame, to catch up after a slow frame"}, Desc.MaxFixedStepsPerFrame);
    Out.TimeScale = Settings.Register<float>({.Name = "p.TimeScale", .Description = "Game time for each second of real time: 0.5 is half speed, 0 pauses", .bCheat = true}, 1.0f);
    const TFunction<void()> OnLogLevelChanged = [&Out]()
    {
        ApplyLogLevel(Out.LogLevel.Get());
    };
    const FString DefaultLogLevel(LogLevelNames[static_cast<int32>(FLog::GetMinimumLevel())]);
    Out.LogLevel = Settings.Register<FString>({.Name = "log.Level", .Description = "The least important log messages that are written", .Options = GetLogLevelNames(), .OnChanged = OnLogLevelChanged}, DefaultLogLevel);
    Out.DebugShow = Settings.Register<FString>({.Name = "debug.Show", .Description = "The debug drawing that is on, such as colliders,contacts; the console's show switches it", .OnChanged = OnDebugShowChanged}, FString());
    Out.Volume = Settings.Register<float>({.Name = "audio.Volume", .Description = "How loud every sound plays, from 0 (silent) to 1", .OnChanged = OnAudioChanged}, 1.0f);

    // The standard buses: music, effects and the UI's sounds, each with its own volume
    for (const FStringView Bus : MAudio::StandardBuses)
    {
        const FString Name = FString::Format("audio.{}Volume", Bus);
        const FString Description = FString::Format("How loud the sounds of the {} bus play, from 0 (silent) to 1", Bus);
        Out.BusVolumes.Add(Settings.Register<float>({.Name = Name, .Description = Description, .OnChanged = OnAudioChanged}, 1.0f));
    }

    // A setting's first value does not run OnChanged, so the log level is applied here
    if (Settings.FindSetting("log.Level")->Source != ESettingLayer::Default)
    {
        ApplyLogLevel(Out.LogLevel.Get());
    }
}

void FApplicationSettings::ApplyToRenderer(const FEngineSettings& Values, MRenderer& Renderer)
{
    Renderer.SetVSync(Values.VSync.Get());
    Renderer.SetShadowCache(Values.ShadowCache.Get());
    Renderer.SetOcclusionCulling(Values.OcclusionCulling.Get());
    Renderer.SetLodError(Values.LodError.Get());
}

void FApplicationSettings::ApplyToAudio(const FEngineSettings& Values, MAudio& Audio)
{
    Audio.SetMasterVolume(Values.Volume.Get());
    for (int32 Index = 0; Index < Values.BusVolumes.Num(); ++Index)
    {
        Audio.SetBusVolume(MAudio::StandardBuses[Index], Values.BusVolumes[Index].Get());
    }
}

void FApplicationSettings::LoadLayouts(const FApplicationDesc& Desc, MUIContext& UI)
{
    if (Desc.IsAutomated())
    {
        return;
    }
    const TResult<FString> LayoutFile = GetUserFile(Desc, "Layouts");
    if (const TResult<void> Loaded = LayoutFile.IsOk() ? UI.SetSettingsFile(LayoutFile.GetValue()) : TResult<void>(LayoutFile.GetError()); Loaded.IsError())
    {
        FLog::Warning(LogApplication, "{} The panels start with their defaults.", Loaded.GetError().Message);
    }
}

TResult<void> FApplicationSettings::SetUserSetting(MSettings& Settings, FStringView Name, FStringView Value)
{
    if (const TResult<void> Set = Settings.SetValue(Name, Value, ESettingLayer::User); Set.IsError())
    {
        return Set;
    }

    // Automated runs have no user file, and keep the change for this run only
    if (Settings.GetFile(ESettingLayer::User).IsEmpty())
    {
        return {};
    }
    return Settings.SaveFile(ESettingLayer::User);
}

TResult<FString> FApplicationSettings::GetUserFile(const FApplicationDesc& Desc, FStringView Folder)
{
    const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
    if (UserData.IsError())
    {
        return UserData.GetError();
    }
    const FString& Name = Desc.UserFileName.IsEmpty() ? Desc.Title : Desc.UserFileName;
    return FPath::Combine(UserData.GetValue(), FString::Format("{}/{}.toml", Folder, Name));
}

TResult<void> FApplicationSettings::ReadGameSettings(const MAssetRegistry& Registry, FAssetId GameSettings, const FStructInfo& Struct, void* OutValues)
{
    if (!GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    const TResult<FString> File = Registry.FindSourcePath(GameSettings, EAssetType::Data);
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

TArray<FString> FApplicationSettings::GetLogLevelNames()
{
    TArray<FString> Names;
    for (const FStringView Name : LogLevelNames)
    {
        Names.Add(FString(Name));
    }
    return Names;
}

void FApplicationSettings::ApplyLogLevel(FStringView Name)
{
    int32 Index = 0;
    for (const FStringView Level : LogLevelNames)
    {
        if (Name == Level)
        {
            FLog::SetMinimumLevel(static_cast<ELogLevel>(Index));
        }
        ++Index;
    }
}
