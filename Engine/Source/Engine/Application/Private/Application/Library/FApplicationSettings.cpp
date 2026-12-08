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
#include "Reflection/Library/FReflection.h"
#include "Rendering/MRenderer.h"
#include "Settings/MSettings.h"
#include "UI/MUIContext.h"

static constexpr FLogCategory LogApplication{"Application"};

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

void FApplicationSettings::Register(MSettings& Settings, const FApplicationDesc& Desc, FEngineSettings& Out)
{
    Out.VSync = Settings.Register<bool>({.Name = "r.VSync", .Description = "Wait for the display between frames"}, Desc.bVSync);
    Out.ShadowCache = Settings.Register<bool>({.Name = "r.ShadowCache", .Description = "Keep the farthest shadow cascade over frames, drawing again only where its casters changed"}, true);
    Out.OcclusionCulling = Settings.Register<bool>({.Name = "r.OcclusionCulling", .Description = "Skip meshes hidden behind what the camera saw last frame, tested against a depth pyramid in a second culling pass"}, true);
    Out.LodError = Settings.Register<float>({.Name = "r.LodError", .Description = "The most pixels a simpler level of detail may stray from the full mesh on screen; 0 draws only full meshes"}, 1.0f);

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
    const FEnumInfo& LogLevels = FReflection::GetEnum<ELogLevel>();
    const FString DefaultLogLevel = LogLevels.Names[LogLevels.Find(static_cast<int64>(FLog::GetMinimumLevel()))];
    Out.LogLevel = Settings.Register<FString>({.Name = "log.Level", .Description = "The least important log messages that are written", .Options = LogLevels.Names, .OnChanged = OnLogLevelChanged}, DefaultLogLevel);
    Out.DebugShow = Settings.Register<FString>({.Name = "debug.Show", .Description = "The debug drawing that is on, such as colliders,contacts; the console's show switches it"}, FString());
    Out.Volume = Settings.Register<float>({.Name = "audio.Volume", .Description = "How loud every sound plays, from 0 (silent) to 1"}, 1.0f);

    // The standard buses: music, effects and the UI's sounds, each with its own volume
    for (const FStringView Bus : MAudio::StandardBuses)
    {
        const FString Name = FString::Format("audio.{}Volume", Bus);
        const FString Description = FString::Format("How loud the sounds of the {} bus play, from 0 (silent) to 1", Bus);
        Out.BusVolumes.Add(Settings.Register<float>({.Name = Name, .Description = Description}, 1.0f));
    }

    // A setting's first value does not run OnChanged, so the log level is applied here
    if (Settings.FindSetting("log.Level")->Source != ESettingLayer::Default)
    {
        ApplyLogLevel(Out.LogLevel.Get());
    }
}

void FApplicationSettings::ConnectRenderer(MSettings& Settings, const FEngineSettings& Values, MRenderer& Renderer)
{
    Renderer.SetVSync(Values.VSync.Get());
    Renderer.SetShadowCache(Values.ShadowCache.Get());
    Renderer.SetOcclusionCulling(Values.OcclusionCulling.Get());
    Renderer.SetLodError(Values.LodError.Get());
    Settings.SetOnChanged("r.VSync", [&Renderer, Setting = Values.VSync]()
    {
        Renderer.SetVSync(Setting.Get());
    });
    Settings.SetOnChanged("r.ShadowCache", [&Renderer, Setting = Values.ShadowCache]()
    {
        Renderer.SetShadowCache(Setting.Get());
    });
    Settings.SetOnChanged("r.OcclusionCulling", [&Renderer, Setting = Values.OcclusionCulling]()
    {
        Renderer.SetOcclusionCulling(Setting.Get());
    });
    Settings.SetOnChanged("r.LodError", [&Renderer, Setting = Values.LodError]()
    {
        Renderer.SetLodError(Setting.Get());
    });
}

void FApplicationSettings::ConnectAudio(MSettings& Settings, const FEngineSettings& Values, MAudio& Audio)
{
    Audio.SetMasterVolume(Values.Volume.Get());
    Settings.SetOnChanged("audio.Volume", [&Audio, Setting = Values.Volume]()
    {
        Audio.SetMasterVolume(Setting.Get());
    });
    for (int32 Index = 0; Index < Values.BusVolumes.Num(); ++Index)
    {
        const FStringView Bus = MAudio::StandardBuses[Index];
        Audio.SetBusVolume(Bus, Values.BusVolumes[Index].Get());
        Settings.SetOnChanged(FString::Format("audio.{}Volume", Bus), [&Audio, Bus, Setting = Values.BusVolumes[Index]]()
        {
            Audio.SetBusVolume(Bus, Setting.Get());
        });
    }
}

void FApplicationSettings::ConnectDebugDraw(MSettings& Settings, const FEngineSettings& Values, MDebugDraw& Debug)
{
    Debug.SetShownList(Values.DebugShow.Get());
    Settings.SetOnChanged("debug.Show", [&Debug, Setting = Values.DebugShow]()
    {
        Debug.SetShownList(Setting.Get());
    });
}

void FApplicationSettings::LoadLayouts(const FApplicationDesc& Desc, MUIContext& UI)
{
    if (Desc.IsAutomated())
    {
        return;
    }
    const TResult<FString> LayoutFile = GetUserFile(Desc, "Layouts");
    if (LayoutFile.IsError())
    {
        FLog::Warning(LogApplication, "{} The panels start with their defaults.", LayoutFile.GetError().Message);
        return;
    }
    if (const TResult<void> Loaded = UI.SetSettingsFile(LayoutFile.GetValue()); Loaded.IsError())
    {
        FLog::Warning(LogApplication, "{} The panels start with their defaults.", Loaded.GetError().Message);
    }
}

TResult<void> FApplicationSettings::SetSetting(MSettings& Settings, FStringView Name, FStringView Value, ESettingLayer Layer)
{
    ENGINE_RETURN_IF_ERROR(Settings.SetValue(Name, Value, Layer));

    // Automated runs have no user file, and keep the change for this run only
    if (Settings.GetFile(Layer).IsEmpty())
    {
        return {};
    }
    return Settings.SaveFile(Layer);
}

TResult<void> FApplicationSettings::ResetSetting(MSettings& Settings, FStringView Name, ESettingLayer Layer)
{
    Settings.ResetValue(Name, Layer);
    if (Settings.GetFile(Layer).IsEmpty())
    {
        return {};
    }
    return Settings.SaveFile(Layer);
}

TResult<FString> FApplicationSettings::GetUserFile(const FApplicationDesc& Desc, FStringView Folder)
{
    const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
    ENGINE_RETURN_IF_ERROR(UserData);
    const FString& Name = Desc.UserFileName.IsEmpty() ? Desc.Title : Desc.UserFileName;
    return FPath::Combine(UserData.GetValue(), FString::Format("{}/{}.toml", Folder, Name));
}

TResult<const FStructInfo*> FApplicationSettings::FindGameSettingsStruct(const MAssetRegistry& Registry, const MComponentRegistry& Types, FAssetId GameSettings)
{
    if (!GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    const TResult<FString> File = Registry.FindSourcePath(GameSettings, EAssetType::Data);
    ENGINE_RETURN_IF_ERROR(File);
    const TResult<FString> Text = FFileSystem::ReadTextFile(File.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);
    const TResult<TArray<FString>> Tables = FPropertyText::GetTableNames(Text.GetValue());
    if (Tables.IsError())
    {
        return MakeError("Cannot read the game settings '{}': {}", File.GetValue(), Tables.GetError().Message);
    }
    const FStructInfo* const Struct = Tables->Num() == 1 ? Types.FindStruct((*Tables)[0]) : nullptr;
    if (Struct == nullptr)
    {
        return MakeError("The game settings '{}' are not ones the game registered: they need one table, named after such a struct, such as [{}].", File.GetValue(),
            Types.GetStructs().IsEmpty() ? FString("ShipGameSettings") : MComponentRegistry::GetKey(*Types.GetStructs()[0]));
    }
    return Struct;
}

TResult<void> FApplicationSettings::ReadGameSettings(const MAssetRegistry& Registry, FAssetId GameSettings, const FStructInfo& Struct, void* OutValues)
{
    if (!GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    const TResult<FString> File = Registry.FindSourcePath(GameSettings, EAssetType::Data);
    ENGINE_RETURN_IF_ERROR(File);
    const TResult<FString> Text = FFileSystem::ReadTextFile(File.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);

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

TResult<void> FApplicationSettings::WriteGameSettings(const MAssetRegistry& Registry, FAssetId GameSettings, const FStructInfo& Struct, const void* Values)
{
    if (!GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    const TResult<FString> File = Registry.FindSourcePath(GameSettings, EAssetType::Data);
    ENGINE_RETURN_IF_ERROR(File);
    return FFileSystem::WriteTextFile(File.GetValue(), FPropertyText::WriteDocument(Struct, Values, MComponentRegistry::GetKey(Struct)));
}

void FApplicationSettings::ApplyLogLevel(FStringView Name)
{
    const FEnumInfo& LogLevels = FReflection::GetEnum<ELogLevel>();
    if (const int32 Index = LogLevels.FindName(Name); Index != IndexNone)
    {
        FLog::SetMinimumLevel(static_cast<ELogLevel>(LogLevels.Values[Index]));
    }
}
