#include "Benchmark/MBenchmark.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/Library/FBuild.h"
#include "Misc/Library/FSystem.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Profiling/MTraceRecording.h"
#include "Reflection/Library/FReflection.h"

static constexpr FLogCategory LogBenchmark{"Benchmark"};

// Seconds of game time before the measured frames, while the caches fill
static constexpr float WarmUpSeconds = 2.0f;

// The longest wait for the assets before the warm-up starts without them
static constexpr uint64 MaxAssetWaitNanoseconds = 60'000'000'000;

MBenchmark::MBenchmark(int32 InMeasuredFrames, int32 InWarmUpFrames)
    : MeasuredFrames(FMath::Max(InMeasuredFrames, 1)), WarmUpFrames(FMath::Max(InWarmUpFrames, 0))
{
    for (TArray<double>& Times : Milliseconds)
    {
        Times.Reserve(MeasuredFrames);
    }
}

TUniquePtr<MBenchmark> MBenchmark::Create(TOptional<float> Seconds, float StepRate)
{
    if (!Seconds.IsSet())
    {
        return nullptr;
    }
    FLog::Info(LogBenchmark, "Measuring {} seconds of game time.", Seconds.GetValue());
    TUniquePtr<MBenchmark> Benchmark = MakeUnique<MBenchmark>(static_cast<int32>(FMath::Ceil(Seconds.GetValue() * StepRate)), static_cast<int32>(WarmUpSeconds * StepRate));
    Benchmark->bWaitingForAssets = true;
    return Benchmark;
}

void MBenchmark::StartPhase(EBenchmarkPhase Phase)
{
    const uint64 Now = FSystem::GetMonotonicNanoseconds();
    if (Phase == EBenchmarkPhase::Frame)
    {
        FrameStart = Now;
        Running = EBenchmarkPhase::Count;
        return;
    }
    if (Running != EBenchmarkPhase::Count)
    {
        AddPhase(Running, Now - RunningStart);
    }
    Running = Phase;
    RunningStart = Now;
}

void MBenchmark::AddPhase(EBenchmarkPhase Phase, uint64 Nanoseconds)
{
    Current[static_cast<int32>(Phase)] += Nanoseconds;
}

void MBenchmark::EndFrame(int32 Entities, int32 Sounds, bool bAssetsLoading)
{
    const uint64 Now = FSystem::GetMonotonicNanoseconds();
    if (Running != EBenchmarkPhase::Count)
    {
        AddPhase(Running, Now - RunningStart);
    }
    if (FrameStart != 0)
    {
        AddPhase(EBenchmarkPhase::Frame, Now - FrameStart);
    }
    Running = EBenchmarkPhase::Count;
    FrameStart = 0;
    // A frame spent waiting for the assets is neither warm-up nor measured
    if (bWaitingForAssets)
    {
        UpdateAssetWait(bAssetsLoading, Now);
    }
    else
    {
        if (IsMeasuring())
        {
            for (int32 Phase = 0; Phase < static_cast<int32>(EBenchmarkPhase::Count); ++Phase)
            {
                Milliseconds[Phase].Add(static_cast<double>(Current[Phase]) / 1.0e6);
            }
            EntitySum += Entities;
            MostEntities = FMath::Max(MostEntities, Entities);
            MostSounds = FMath::Max(MostSounds, Sounds);
            ++Measured;
        }
        ++Seen;
    }
    for (uint64& Nanoseconds : Current)
    {
        Nanoseconds = 0;
    }
}

void MBenchmark::UpdateAssetWait(bool bAssetsLoading, uint64 Now)
{
    if (AssetWaitStart == 0)
    {
        AssetWaitStart = Now;
    }
    const bool bTimedOut = Now - AssetWaitStart >= MaxAssetWaitNanoseconds;
    if (bAssetsLoading && !bTimedOut)
    {
        return;
    }
    bWaitingForAssets = false;
    AssetWaitSeconds = static_cast<double>(Now - AssetWaitStart) / 1.0e9;
    if (bTimedOut)
    {
        FLog::Warning(LogBenchmark, "The assets still load after {} seconds; the run starts without them.", MaxAssetWaitNanoseconds / 1'000'000'000);
        return;
    }
    FLog::Info(LogBenchmark, "Waited {:.2f} seconds for the assets to load.", AssetWaitSeconds);
}

void MBenchmark::AddNote(FStringView Name, FStringView Value)
{
    for (FNote& Note : Notes)
    {
        if (Note.Name == Name)
        {
            Note.Value = FString(Value);
            return;
        }
    }
    Notes.Add({.Name = FString(Name), .Value = FString(Value)});
}

double MBenchmark::GetAverage(EBenchmarkPhase Phase) const
{
    const TArray<double>& Times = Milliseconds[static_cast<int32>(Phase)];
    double Sum = 0.0;
    for (const double Time : Times)
    {
        Sum += Time;
    }
    return Times.IsEmpty() ? 0.0 : Sum / static_cast<double>(Times.Num());
}

double MBenchmark::GetPercentile(EBenchmarkPhase Phase, double Fraction) const
{
    TArray<double> Sorted = Milliseconds[static_cast<int32>(Phase)];
    if (Sorted.IsEmpty())
    {
        return 0.0;
    }
    Sorted.Sort();
    // The nearest rank: the smallest time that Fraction of the frames stay within
    const int32 Rank = static_cast<int32>(FMath::Ceil(FMath::Clamp(Fraction, 0.0, 1.0) * static_cast<double>(Sorted.Num())));
    return Sorted[FMath::Clamp(Rank - 1, 0, Sorted.Num() - 1)];
}

FString MBenchmark::WriteReport(FStringView Program, FStringView Build) const
{
    const double AverageFrame = GetAverage(EBenchmarkPhase::Frame);
    const double SlowestHundredth = GetPercentile(EBenchmarkPhase::Frame, 0.99);
    FString Text = "[Benchmark]\n";
    Text += FString::Format("Program = \"{}\"\nBuild = \"{}\"\nFrames = {}\nWarmUpFrames = {}\n", Program, Build, Measured, WarmUpFrames);
    Text += FString::Format("AverageFps = {:.1f}\nOnePercentLowFps = {:.1f}\n", AverageFrame > 0.0 ? 1000.0 / AverageFrame : 0.0, SlowestHundredth > 0.0 ? 1000.0 / SlowestHundredth : 0.0);
    Text += FString::Format("AverageEntities = {}\nMostEntities = {}\nMostSounds = {}\n", Measured > 0 ? EntitySum / Measured : 0, MostEntities, MostSounds);
    Text += FString::Format("AssetWaitSeconds = {:.3f}\n", AssetWaitSeconds);
    if (!Notes.IsEmpty())
    {
        Text += "\n[Notes]\n";
        for (const FNote& Note : Notes)
        {
            Text += FString::Format("{} = \"{}\"\n", Note.Name, Note.Value);
        }
    }
    const FEnumInfo& PhaseNames = FReflection::GetEnum<EBenchmarkPhase>();
    for (int32 Phase = 0; Phase < static_cast<int32>(EBenchmarkPhase::Count); ++Phase)
    {
        const EBenchmarkPhase Kind = static_cast<EBenchmarkPhase>(Phase);
        Text += FString::Format("\n[Milliseconds.{}]\nAverage = {:.3f}\nMedian = {:.3f}\nP95 = {:.3f}\nP99 = {:.3f}\nMost = {:.3f}\n", PhaseNames.Names[PhaseNames.Find(Phase)], GetAverage(Kind), GetPercentile(Kind, 0.5), GetPercentile(Kind, 0.95), GetPercentile(Kind, 0.99), GetPercentile(Kind, 1.0));
    }
    return Text;
}

FString MBenchmark::GetSummary() const
{
    const double AverageFrame = GetAverage(EBenchmarkPhase::Frame);
    return FString::Format("{} frames at {:.1f} fps: frame {:.2f} ms on average, {:.2f} ms at the 99th percentile; fixed steps {:.2f} ms, update {:.2f} ms, render {:.2f} ms, present {:.2f} ms; up to {} entities and {} sounds.", Measured, AverageFrame > 0.0 ? 1000.0 / AverageFrame : 0.0, AverageFrame,
        GetPercentile(EBenchmarkPhase::Frame, 0.99), GetAverage(EBenchmarkPhase::FixedSteps), GetAverage(EBenchmarkPhase::Update), GetAverage(EBenchmarkPhase::Render), GetAverage(EBenchmarkPhase::Present), MostEntities, MostSounds);
}

void MBenchmark::Finish(FStringView Program, FStringView ReportPath) const
{
    FLog::Info(LogBenchmark, "{}", GetSummary());

    // Without a file named, the report goes among the user's benchmarks, named after the program and the time
    FString Path(ReportPath);
    if (Path.IsEmpty())
    {
        const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
        if (UserData.IsError())
        {
            FLog::Error(LogBenchmark, "The benchmark report cannot be written: {}", UserData.GetError().Message);
            return;
        }
        const FLocalTime Now = FSystem::ToLocalTime(FSystem::GetUnixSeconds());
        const FString Stamp = FString::Format("{:04}-{:02}-{:02} {:02}-{:02}-{:02}", Now.Year, Now.Month, Now.Day, Now.Hour, Now.Minute, Now.Second);
        Path = FPath::Combine(UserData.GetValue(), FString::Format("Benchmarks/{} {}.toml", Program, Stamp));
    }
    if (const TResult<void> Written = FFileSystem::WriteTextFile(Path, WriteReport(Program, FBuild::GetConfigurationName())); Written.IsError())
    {
        FLog::Error(LogBenchmark, "The benchmark report cannot be written: {}", Written.GetError().Message);
        return;
    }
    FLog::Info(LogBenchmark, "The report is in '{}'.", Path);

#if !ENGINE_BUILD_SHIPPING
    // The last frames as a trace beside it, for Insights
    const FString TracePath = FPath::Combine(FPath::GetDirectory(Path), FString::Format("{}.{}", FPath::GetBaseFileName(Path), MTraceRecording::FileExtension));
    if (const TResult<void> Saved = MTraceRecording::Capture().Save(TracePath); Saved.IsError())
    {
        FLog::Warning(LogBenchmark, "The benchmark trace cannot be saved: {}", Saved.GetError().Message);
        return;
    }
    FLog::Info(LogBenchmark, "The trace of its last frames is in '{}'.", TracePath);
#endif
}
