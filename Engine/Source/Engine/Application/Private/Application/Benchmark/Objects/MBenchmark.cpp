#include "Application/Benchmark/Objects/MBenchmark.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LBuildLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Profiling/Objects/MTraceRecording.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"

static constexpr FLogCategory LogBenchmark = FLogCategory("Benchmark");

// Seconds of game time before the measured frames, while the caches fill
static constexpr float WarmUpSeconds = 2.0f;

MBenchmark::MBenchmark(int32 InMeasuredFrames, int32 InWarmUpFrames)
    : MeasuredFrames(LMathLibrary::Max(InMeasuredFrames, 1)), WarmUpFrames(LMathLibrary::Max(InWarmUpFrames, 0))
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
    LLogLibrary::Info(LogBenchmark, "Measuring {} seconds of game time.", Seconds.GetValue());
    return MakeUnique<MBenchmark>(static_cast<int32>(LMathLibrary::Ceil(Seconds.GetValue() * StepRate)), static_cast<int32>(WarmUpSeconds * StepRate));
}

void MBenchmark::StartPhase(EBenchmarkPhase Phase)
{
    const uint64 Now = LSystemLibrary::GetMonotonicNanoseconds();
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

void MBenchmark::EndFrame(int32 Entities, int32 Sounds, bool bWaiting)
{
    const uint64 Now = LSystemLibrary::GetMonotonicNanoseconds();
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
    if (!bWaiting)
    {
        if (IsMeasuring())
        {
            for (int32 Phase = 0; Phase < static_cast<int32>(EBenchmarkPhase::Count); ++Phase)
            {
                Milliseconds[Phase].Add(static_cast<double>(Current[Phase]) / 1.0e6);
            }
            EntitySum += Entities;
            MostEntities = LMathLibrary::Max(MostEntities, Entities);
            MostSounds = LMathLibrary::Max(MostSounds, Sounds);
            ++Measured;
        }
        ++Seen;
    }
    for (uint64& Nanoseconds : Current)
    {
        Nanoseconds = 0;
    }
}

void MBenchmark::SetAssetWait(double Seconds, bool bLoaded)
{
    AssetWaitSeconds = Seconds;
    bAssetsLoaded = bLoaded;
}

void MBenchmark::AddNote(FStringView Name, FStringView Value)
{
    for (FBenchmarkNote& Note : Notes)
    {
        if (Note.Name == Name)
        {
            Note.Value = FString(Value);
            return;
        }
    }
    Notes.Add(FBenchmarkNote(Name, Value));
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
    const int32 Rank = static_cast<int32>(LMathLibrary::Ceil(LMathLibrary::Clamp(Fraction, 0.0, 1.0) * static_cast<double>(Sorted.Num())));
    return Sorted[LMathLibrary::Clamp(Rank - 1, 0, Sorted.Num() - 1)];
}

FBenchmarkTimes MBenchmark::MakeTimes(EBenchmarkPhase Phase) const
{
    FBenchmarkTimes Times;
    Times.Average = GetAverage(Phase);
    Times.Median = GetPercentile(Phase, 0.5);
    Times.P95 = GetPercentile(Phase, 0.95);
    Times.P99 = GetPercentile(Phase, 0.99);
    Times.Most = GetPercentile(Phase, 1.0);
    return Times;
}

FBenchmarkReport MBenchmark::GetReport(FStringView Program, FStringView Build) const
{
    const double AverageFrame = GetAverage(EBenchmarkPhase::Frame);
    const double SlowestHundredth = GetPercentile(EBenchmarkPhase::Frame, 0.99);
    FBenchmarkReport Report;
    Report.Program = FString(Program);
    Report.Build = FString(Build);
    Report.Frames = Measured;
    Report.WarmUpFrames = WarmUpFrames;
    Report.AverageFps = AverageFrame > 0.0 ? 1000.0 / AverageFrame : 0.0;
    Report.OnePercentLowFps = SlowestHundredth > 0.0 ? 1000.0 / SlowestHundredth : 0.0;
    Report.AverageEntities = Measured > 0 ? EntitySum / Measured : 0;
    Report.MostEntities = MostEntities;
    Report.MostSounds = MostSounds;
    Report.AssetWaitSeconds = AssetWaitSeconds;
    Report.bAssetsLoaded = bAssetsLoaded;
    Report.Notes = Notes;
    for (int32 Phase = 0; Phase < static_cast<int32>(EBenchmarkPhase::Count); ++Phase)
    {
        Report.Times[Phase] = MakeTimes(static_cast<EBenchmarkPhase>(Phase));
    }
    return Report;
}

FString MBenchmark::WriteReport(const FBenchmarkReport& Report)
{
    FString Text = "[Benchmark]\n";
    Text += FString::Format("Program = \"{}\"\nBuild = \"{}\"\nFrames = {}\nWarmUpFrames = {}\n", Report.Program, Report.Build, Report.Frames, Report.WarmUpFrames);
    Text += FString::Format("AverageFps = {:.1f}\nOnePercentLowFps = {:.1f}\n", Report.AverageFps, Report.OnePercentLowFps);
    Text += FString::Format("AverageEntities = {}\nMostEntities = {}\nMostSounds = {}\n", Report.AverageEntities, Report.MostEntities, Report.MostSounds);
    Text += FString::Format("AssetWaitSeconds = {:.3f}\nAssetsLoaded = {}\n", Report.AssetWaitSeconds, Report.bAssetsLoaded);
    if (!Report.Notes.IsEmpty())
    {
        Text += "\n[Notes]\n";
        for (const FBenchmarkNote& Note : Report.Notes)
        {
            Text += FString::Format("{} = \"{}\"\n", Note.Name, Note.Value);
        }
    }
    if (!Report.Traced.IsEmpty())
    {
        Text += "\n[Traced]\n";
        for (const FBenchmarkMedian& Median : Report.Traced)
        {
            Text += FString::Format("\"{}\" = {:.3f}\n", Median.Name, Median.Median);
        }
    }
    const FEnumInfo& PhaseNames = LReflectionLibrary::GetEnum<EBenchmarkPhase>();
    for (int32 Phase = 0; Phase < static_cast<int32>(EBenchmarkPhase::Count); ++Phase)
    {
        const FBenchmarkTimes& Times = Report.Times[Phase];
        Text += FString::Format("\n[Milliseconds.{}]\nAverage = {:.3f}\nMedian = {:.3f}\nP95 = {:.3f}\nP99 = {:.3f}\nMost = {:.3f}\n", PhaseNames.Names[PhaseNames.Find(Phase)], Times.Average, Times.Median, Times.P95, Times.P99, Times.Most);
    }
    return Text;
}

FTomlNode MBenchmark::ReadValue(const FTomlNode& Root, FStringView Key, FString& OutMissing)
{
    const FTomlNode Node = Root.AtPath(Key);
    if (!Node.IsValid() && OutMissing.IsEmpty())
    {
        OutMissing = FString(Key);
    }
    return Node;
}

FBenchmarkTimes MBenchmark::ReadTimes(const FTomlNode& Root, const FString& Table, FString& OutMissing)
{
    FBenchmarkTimes Times;
    Times.Average = ReadValue(Root, Table + ".Average", OutMissing).GetNumber().Get(0.0);
    Times.Median = ReadValue(Root, Table + ".Median", OutMissing).GetNumber().Get(0.0);
    Times.P95 = ReadValue(Root, Table + ".P95", OutMissing).GetNumber().Get(0.0);
    Times.P99 = ReadValue(Root, Table + ".P99", OutMissing).GetNumber().Get(0.0);
    Times.Most = ReadValue(Root, Table + ".Most", OutMissing).GetNumber().Get(0.0);
    return Times;
}

TResult<FBenchmarkReport> MBenchmark::ReadReport(FStringView Path)
{
    const TResult<FTomlNode> File = FTomlNode::ReadFile(Path);
    if (File.IsError())
    {
        return File.GetError();
    }
    const FTomlNode& Root = File.GetValue();

    // Every value must be there, so a key renamed on one side fails loudly instead of reading 0
    FString Missing;
    FBenchmarkReport Report;
    Report.Program = ReadValue(Root, "Benchmark.Program", Missing).GetString().Get(FString());
    Report.Build = ReadValue(Root, "Benchmark.Build", Missing).GetString().Get(FString());
    Report.Frames = ReadValue(Root, "Benchmark.Frames", Missing).GetInt32().Get(0);
    Report.WarmUpFrames = ReadValue(Root, "Benchmark.WarmUpFrames", Missing).GetInt32().Get(0);
    Report.AverageFps = ReadValue(Root, "Benchmark.AverageFps", Missing).GetNumber().Get(0.0);
    Report.OnePercentLowFps = ReadValue(Root, "Benchmark.OnePercentLowFps", Missing).GetNumber().Get(0.0);
    Report.AverageEntities = ReadValue(Root, "Benchmark.AverageEntities", Missing).GetInteger().Get(0);
    Report.MostEntities = ReadValue(Root, "Benchmark.MostEntities", Missing).GetInteger().Get(0);
    Report.MostSounds = ReadValue(Root, "Benchmark.MostSounds", Missing).GetInteger().Get(0);
    Report.AssetWaitSeconds = ReadValue(Root, "Benchmark.AssetWaitSeconds", Missing).GetNumber().Get(0.0);
    Report.bAssetsLoaded = ReadValue(Root, "Benchmark.AssetsLoaded", Missing).GetBool().Get(false);
    const FTomlNode Notes = Root["Notes"];
    for (const FString& Name : Notes.GetKeys())
    {
        Report.Notes.Add(FBenchmarkNote(Name, Notes[Name].GetString().Get(FString())));
    }
    const FTomlNode Traced = Root["Traced"];
    for (const FString& Name : Traced.GetKeys())
    {
        Report.Traced.Add(FBenchmarkMedian(Name, Traced[Name].GetNumber().Get(0.0)));
    }
    const FEnumInfo& PhaseNames = LReflectionLibrary::GetEnum<EBenchmarkPhase>();
    for (int32 Phase = 0; Phase < static_cast<int32>(EBenchmarkPhase::Count); ++Phase)
    {
        Report.Times[Phase] = ReadTimes(Root, FString::Format("Milliseconds.{}", PhaseNames.Names[PhaseNames.Find(Phase)]), Missing);
    }
    if (!Missing.IsEmpty())
    {
        return MakeError("The benchmark report '{}' has no {}.", Path, Missing);
    }
    return Report;
}

TArray<FBenchmarkMedian> MBenchmark::GetTracedMedians(TArrayView<const FTraceFrame> Frames)
{
    // Each frame's value of each name, then the middle one of each
    TMap<FString, TArray<double>> Values;
    for (const FTraceFrame& Frame : Frames)
    {
        TMap<FString, double> InFrame;
        for (const FTraceZone& Zone : Frame.Zones)
        {
            if (FStringView(Zone.Name).StartsWith("GPU."))
            {
                InFrame.FindOrAdd(FString(Zone.Name)) += Zone.GetMilliseconds();
            }
        }
        for (const FTraceCounter& Counter : Frame.Counters)
        {
            InFrame.FindOrAdd(FString(Counter.Name)) = Counter.Value;
        }
        for (const auto& [Name, Value] : InFrame)
        {
            Values.FindOrAdd(Name).Add(Value);
        }
    }
    TArray<FBenchmarkMedian> Medians;
    for (auto& [Name, Sorted] : Values)
    {
        Sorted.Sort();
        Medians.Add(FBenchmarkMedian(Name, Sorted[(Sorted.Num() - 1) / 2]));
    }
    Medians.Sort([](const FBenchmarkMedian& A, const FBenchmarkMedian& B)
    {
        return A.Name < B.Name;
    });
    return Medians;
}

FString MBenchmark::GetSummary() const
{
    const double AverageFrame = GetAverage(EBenchmarkPhase::Frame);
    return FString::Format("{} frames at {:.1f} fps: frame {:.2f} ms on average, {:.2f} ms at the 99th percentile; fixed steps {:.2f} ms, update {:.2f} ms, render {:.2f} ms, present {:.2f} ms; up to {} entities and {} sounds.", Measured, AverageFrame > 0.0 ? 1000.0 / AverageFrame : 0.0, AverageFrame,
        GetPercentile(EBenchmarkPhase::Frame, 0.99), GetAverage(EBenchmarkPhase::FixedSteps), GetAverage(EBenchmarkPhase::Update), GetAverage(EBenchmarkPhase::Render), GetAverage(EBenchmarkPhase::Present), MostEntities, MostSounds);
}

void MBenchmark::Finish(FStringView Program, FStringView ReportPath) const
{
    LLogLibrary::Info(LogBenchmark, "{}", GetSummary());

    // Without a file named, the report goes among the user's benchmarks
    FString Path(ReportPath);
    if (Path.IsEmpty())
    {
        const TResult<FString> UserData = LPlatformPathsLibrary::GetEngineUserDirectory();
        if (UserData.IsError())
        {
            LLogLibrary::Error(LogBenchmark, "The benchmark report cannot be written: {}", UserData.GetError().Message);
            return;
        }
        Path = LPathLibrary::Combine(UserData.GetValue(), FString::Format("Benchmarks/{} {}.toml", Program, LSystemLibrary::GetLocalFileStamp()));
    }
    FBenchmarkReport Report = GetReport(Program, LBuildLibrary::GetConfigurationName());
#if !ENGINE_BUILD_SHIPPING
    const MTraceRecording Recording = MTraceRecording::Capture();
    Report.Traced = GetTracedMedians(Recording.GetFrames());
#endif
    if (const TResult<void> Written = LFileSystemLibrary::WriteTextFile(Path, WriteReport(Report)); Written.IsError())
    {
        LLogLibrary::Error(LogBenchmark, "The benchmark report cannot be written: {}", Written.GetError().Message);
        return;
    }
    LLogLibrary::Info(LogBenchmark, "The report is in '{}'.", Path);

#if !ENGINE_BUILD_SHIPPING
    // The last frames as a trace beside it, for Insights
    const FString TracePath = LPathLibrary::Combine(LPathLibrary::GetDirectory(Path), FString::Format("{}.{}", LPathLibrary::GetBaseFileName(Path), MTraceRecording::FileExtension));
    if (const TResult<void> Saved = Recording.Save(TracePath); Saved.IsError())
    {
        LLogLibrary::Warning(LogBenchmark, "The benchmark trace cannot be saved: {}", Saved.GetError().Message);
        return;
    }
    LLogLibrary::Info(LogBenchmark, "The trace of its last frames is in '{}'.", TracePath);
#endif
}
