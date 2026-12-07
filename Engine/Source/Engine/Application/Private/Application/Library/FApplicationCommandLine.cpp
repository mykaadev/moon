#include "Application/Library/FApplicationCommandLine.h"

#include "Application/Data/FApplicationDesc.h"
#include "Application/MApplication.h"
#include "DeveloperTools/Library/FScriptedClicks.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Rendering/Library/FGoldenImages.h"

static constexpr FLogCategory LogApplication{"Application"};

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
    if (const TResult<void> Applied = ApplyExitAfterFrames(Desc, CommandLine); Applied.IsError())
    {
        return Applied;
    }
    if (const TOptional<FString> Scene = CommandLine.GetValue("Scene"))
    {
        const TOptional<FAssetId> Id = FAssetId::Parse(Scene.GetValue());
        if (!Id.IsSet())
        {
            return MakeError("-Scene takes the asset id of a scene, such as -Scene=6f1c2a4e-0b7d-4c3e-9a51-2d8e7f60b913.");
        }
        Desc.StartupScene = Id.GetValue();
    }
    if (const TResult<void> Applied = ApplyGolden(Desc, CommandLine); Applied.IsError())
    {
        return Applied;
    }
    if (const TResult<void> Applied = ApplyBenchmark(Desc, CommandLine); Applied.IsError())
    {
        return Applied;
    }
    Desc.bOffscreen = CommandLine.HasFlag("Offscreen");
    Desc.bValidation = Desc.bValidation || CommandLine.HasFlag("Validation");
    Desc.bReadCooked = !CommandLine.HasFlag("NoCooked") && !Desc.Golden.IsSet();

    // After -Golden, which also picks the last frame
    if (const TOptional<FString> Clicks = CommandLine.GetValue("Click"))
    {
        if (!Desc.ExitAfterFrames.IsSet())
        {
            return MakeError("-Click needs -ExitAfterFrames: it is for automated runs.");
        }
        TResult<TArray<FScriptedClick>> Parsed = FScriptedClicks::Parse(Clicks.GetValue());
        if (Parsed.IsError())
        {
            return Parsed.GetError();
        }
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

TResult<void> FApplicationCommandLine::ApplyGolden(FApplicationDesc& Desc, const MCommandLine& CommandLine)
{
    // A golden-image test picks the scene, the size and the frame; the frame is saved and compared at the end
    const TOptional<FString> GoldenFile = CommandLine.GetValue("Golden");
    if (!GoldenFile.IsSet())
    {
        return {};
    }
    TResult<FGoldenImage> Loaded = FGoldenImages::Load(GoldenFile.GetValue());
    if (Loaded.IsError())
    {
        return Loaded.GetError();
    }
    Desc.Golden = Loaded.StealValue();
    Desc.StartupScene = Desc.Golden->Scene;
    Desc.ExitAfterFrames = Desc.Golden->Frames;
    Desc.WindowWidth = Desc.Golden->Width;
    Desc.WindowHeight = Desc.Golden->Height;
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
