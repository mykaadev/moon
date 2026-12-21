#include "Application/Library/FApplicationCommandLine.h"

#include "Application/Data/FApplicationDesc.h"
#include "Application/Data/FLogSettings.h"
#include "Application/MApplication.h"
#include "Assets/Data/FAssetSettings.h"
#include "Assets/MAssetRegistry.h"
#include "DeveloperTools/Library/FScriptedClicks.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Rendering/Data/FRenderSettings.h"
#include "Rendering/Library/FGoldenImages.h"
#include "World/FWorldAssetTypes.h"

static constexpr FLogCategory LogApplication = FLogCategory("Application");

void FApplicationCommandLine::ResolveStartupScene(FApplicationDesc& Desc, const MAssetRegistry& Assets)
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
        FLog::Warning(LogApplication, "-Scene: {} The project's startup scene opens instead.", Scene.GetError().Message);
    }
    Desc.StartupSceneName.Clear();
}

TUniquePtr<MApplication> FApplicationCommandLine::CreateApplication(FApplicationDesc& Desc, const MCommandLine& CommandLine)
{
    if (const TResult<void> Applied = Apply(Desc, CommandLine); Applied.IsError())
    {
        FLog::Error(LogApplication, "{}", Applied.GetError().Message);
        return nullptr;
    }
    TResult<TUniquePtr<MApplication>> Application = MApplication::Create(Desc);
    if (Application.IsError())
    {
        FLog::Error(LogApplication, "{}", Application.GetError().Message);
        return nullptr;
    }
    return Application.StealValue();
}

TResult<void> FApplicationCommandLine::Apply(FApplicationDesc& Desc, const MCommandLine& CommandLine)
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
    Desc.bValidation = Desc.bValidation || CommandLine.HasFlag("Validation");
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
        TResult<TArray<FScriptedClick>> Parsed = FScriptedClicks::Parse(Clicks.GetValue());
        ENGINE_RETURN_IF_ERROR(Parsed);
        Desc.ScriptedClicks = Parsed.StealValue();
    }
    return {};
}

TResult<void> FApplicationCommandLine::ApplyExitAfterFrames(FApplicationDesc& Desc, const MCommandLine& CommandLine)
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

TResult<void> FApplicationCommandLine::ApplySize(FApplicationDesc& Desc, const MCommandLine& CommandLine)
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
    return {};
}

TResult<void> FApplicationCommandLine::ApplyGolden(FApplicationDesc& Desc, const MCommandLine& CommandLine)
{
    // A golden-image test picks the scene, the size and the frame
    const TOptional<FString> GoldenFile = CommandLine.GetValue("Golden");
    if (!GoldenFile.IsSet())
    {
        return {};
    }
    TResult<FGoldenImage> Loaded = FGoldenImages::Load(GoldenFile.GetValue());
    ENGINE_RETURN_IF_ERROR(Loaded);
    Desc.Golden = Loaded.StealValue();
    Desc.StartupScene = Desc.Golden->Scene;
    Desc.StartupSceneName.Clear();
    Desc.ExitAfterFrames = Desc.Golden->Frames;
    Desc.WindowWidth = Desc.Golden->Width;
    Desc.WindowHeight = Desc.Golden->Height;

    // Golden-image tests read the sources, so the pixels never depend on what a machine has cooked. A test of
    // cooked data turns it on again with its own arguments
    Desc.CommandLine.AddArguments(FString::Format("-{}=false", FAssetSettings::ReadCookedName));
    Desc.CommandLine.AddArguments(Desc.Golden->Arguments);
    const TOptional<FString> Output = CommandLine.GetValue("GoldenOutput");
    Desc.GoldenOutputDirectory = Output.IsSet() ? Output.GetValue() : FFileSystem::GetTempDirectory();
    return {};
}

TResult<void> FApplicationCommandLine::ApplyBenchmark(FApplicationDesc& Desc, const MCommandLine& CommandLine)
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
