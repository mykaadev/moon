#include "Application/Libraries/LApplicationCommandLineLibrary.h"

#include "Application/DeveloperTools/Libraries/LScriptedClicksLibrary.h"
#include "Application/Objects/MApplication.h"
#include "Application/Types/FApplicationDesc.h"
#include "Application/Types/FLogSettings.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Audio/Subsystems/SAudioSubsystem.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Rendering/Libraries/LGoldenImagesLibrary.h"
#include "Rendering/Types/FRenderSettings.h"
#include "World/Types/FWorldAssetTypes.h"

static constexpr FLogCategory LogApplication = FLogCategory("Application");

void LApplicationCommandLineLibrary::ResolveStartupScene(FApplicationDesc& Desc, const MAssetRegistry& Assets)
{
    if (Desc.StartupSceneName.IsEmpty())
    {
        return;
    }
    if (const TResult<FAssetEntry> Scene = Assets.Resolve(Desc.StartupSceneName, FWorldAssetTypes::Scene); Scene.IsOk())
    {
        Desc.StartupScene = Scene->Id;
    }
    else
    {
        LLogLibrary::Warning(LogApplication, "-Scene: {} The project's startup scene opens instead.", Scene.GetError().Message);
    }
    Desc.StartupSceneName.Clear();
}

TUniquePtr<MApplication> LApplicationCommandLineLibrary::CreateApplication(FApplicationDesc& Desc, const FCommandLine& CommandLine)
{
    if (const TResult<void> Applied = Apply(Desc, CommandLine); Applied.IsError())
    {
        LLogLibrary::Error(LogApplication, "{}", Applied.GetError().Message);
        return nullptr;
    }
    TResult<TUniquePtr<MApplication>> Application = MApplication::Create(Desc);
    if (Application.IsError())
    {
        LLogLibrary::Error(LogApplication, "{}", Application.GetError().Message);
        return nullptr;
    }
    return Application.StealValue();
}

TResult<void> LApplicationCommandLineLibrary::Apply(FApplicationDesc& Desc, const FCommandLine& CommandLine)
{
    Desc.CommandLine = CommandLine;
    ENGINE_RETURN_IF_ERROR(ApplyExitAfterFrames(Desc, CommandLine));
    if (const TOptional<FString> Scene = CommandLine.GetValue("Scene"))
    {
        const TOptional<FAssetId> Id = FAssetId::Parse(Scene.GetValue());
        Desc.StartupScene = Id.IsSet() ? Id.GetValue() : Desc.StartupScene;
        Desc.StartupSceneName = Id.IsSet() ? FString() : Scene.GetValue();
    }
    ENGINE_RETURN_IF_ERROR(ApplySize(Desc, CommandLine));
    ENGINE_RETURN_IF_ERROR(ApplyGolden(Desc, CommandLine));
    ENGINE_RETURN_IF_ERROR(ApplyBenchmark(Desc, CommandLine));
    Desc.bOffscreen = CommandLine.HasFlag("Offscreen");
    Desc.Renderer.bValidation = ENGINE_BUILD_DEBUG != 0 || CommandLine.HasFlag("Validation");
    Desc.Renderer.bOnlyBase = Desc.CommandLine.HasFlag("GpuBase");
    if (CommandLine.HasFlag("NoSound"))
    {
        SAudioSubsystem::PlayUnheard();
    }
    if (CommandLine.HasFlag("Verbose"))
    {
        Desc.CommandLine.AddArguments(FString::Format("-{}=Verbose", FLogSettings::LevelName));
    }

    // After -Golden, which also picks the last frame
    if (const TOptional<FString> Clicks = CommandLine.GetValue("Click"))
    {
        if (!Desc.ExitAfterFrames.IsSet())
        {
            return MakeError("-Click needs -ExitAfterFrames: it is for automated runs.");
        }
        TResult<TArray<FScriptedClick>> Parsed = LScriptedClicksLibrary::Parse(Clicks.GetValue());
        ENGINE_RETURN_IF_ERROR(Parsed);
        Desc.ScriptedClicks = Parsed.StealValue();
    }
    return {};
}

TResult<void> LApplicationCommandLineLibrary::ApplyExitAfterFrames(FApplicationDesc& Desc, const FCommandLine& CommandLine)
{
    if (CommandLine.HasFlag("ExitAfterFrames"))
    {
        const TOptional<int64> Frames = CommandLine.GetInt("ExitAfterFrames");
        if (!Frames.IsSet() || Frames.GetValue() <= 0)
        {
            return MakeError("-ExitAfterFrames needs a positive whole number, for example -ExitAfterFrames=60.");
        }
        Desc.ExitAfterFrames = static_cast<uint64>(Frames.GetValue());
    }
    if (const TOptional<FString> Screenshot = CommandLine.GetValue("Screenshot"))
    {
        if (!Desc.ExitAfterFrames.IsSet())
        {
            return MakeError("-Screenshot needs -ExitAfterFrames, which picks the frame to save.");
        }
        Desc.ScreenshotPath = Screenshot.GetValue();
    }
    return {};
}

TResult<void> LApplicationCommandLineLibrary::ApplySize(FApplicationDesc& Desc, const FCommandLine& CommandLine)
{
    if (!CommandLine.HasFlag("Size"))
    {
        return {};
    }
    const TArray<FString> Sides = CommandLine.GetValue("Size").Get(FString()).Split("x");
    const int32 Width = Sides.Num() == 2 ? Sides[0].ToInt32().Get(0) : 0;
    const int32 Height = Sides.Num() == 2 ? Sides[1].ToInt32().Get(0) : 0;
    if (Width <= 0 || Height <= 0)
    {
        return MakeError("-Size needs a width and a height, for example -Size=1920x1080.");
    }
    Desc.WindowWidth = Width;
    Desc.WindowHeight = Height;
    Desc.bWindowSettings = false;
    return {};
}

TResult<void> LApplicationCommandLineLibrary::ApplyGolden(FApplicationDesc& Desc, const FCommandLine& CommandLine)
{
    // A golden-image test picks the scene, the size and the frame
    const TOptional<FString> GoldenFile = CommandLine.GetValue("Golden");
    if (!GoldenFile.IsSet())
    {
        return {};
    }
    TResult<FGoldenImage> Loaded = LGoldenImagesLibrary::Load(GoldenFile.GetValue());
    ENGINE_RETURN_IF_ERROR(Loaded);
    Desc.Golden = Loaded.StealValue();
    Desc.StartupScene = Desc.Golden->Scene;
    Desc.StartupSceneName.Clear();
    Desc.ExitAfterFrames = Desc.Golden->Frames;
    Desc.WindowWidth = Desc.Golden->Width;
    Desc.WindowHeight = Desc.Golden->Height;
    Desc.CommandLine.AddArguments(Desc.Golden->Arguments);
    const TOptional<FString> Output = CommandLine.GetValue("GoldenOutput");
    Desc.GoldenOutputDirectory = Output.IsSet() ? Output.GetValue() : LFileSystemLibrary::GetTempDirectory();
    return {};
}

TResult<void> LApplicationCommandLineLibrary::ApplyBenchmark(FApplicationDesc& Desc, const FCommandLine& CommandLine)
{
    if (CommandLine.HasFlag("Benchmark"))
    {
        const TOptional<FString> Value = CommandLine.GetValue("Benchmark");
        const TOptional<double> Seconds = Value.IsSet() && !Value->IsEmpty() ? Value->View().ToDouble() : TOptional<double>(30.0);
        if (!Seconds.IsSet() || Seconds.GetValue() <= 0.0)
        {
            return MakeError("-Benchmark takes the seconds of game time to measure, for example -Benchmark=60.");
        }
        Desc.BenchmarkSeconds = static_cast<float>(Seconds.GetValue());

        // A benchmark measures how fast frames can be made, not the display's rate
        Desc.CommandLine.AddArguments(FString::Format("-{}=false", FRenderSettings::VSyncName));
    }
    if (const TOptional<FString> Report = CommandLine.GetValue("BenchmarkReport"))
    {
        if (!Desc.BenchmarkSeconds.IsSet())
        {
            return MakeError("-BenchmarkReport needs -Benchmark.");
        }
        Desc.BenchmarkReportPath = Report.GetValue();
    }
    return {};
}
