#include "Benchmark/MBenchmark.h"

MBenchmark::MBenchmark(int32 InMeasuredFrames, int32 InWarmUpFrames)
    : MeasuredFrames(FMath::Max(InMeasuredFrames, 1))
    , WarmUpFrames(FMath::Max(InWarmUpFrames, 0))
{
    for (TArray<double>& Times : Milliseconds)
    {
        Times.Reserve(MeasuredFrames);
    }
}

void MBenchmark::AddPhase(EBenchmarkPhase Phase, uint64 Nanoseconds)
{
    Current[static_cast<int32>(Phase)] += Nanoseconds;
}

void MBenchmark::EndFrame(int32 Entities, int32 Sounds)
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
    for (uint64& Nanoseconds : Current)
    {
        Nanoseconds = 0;
    }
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

FStringView MBenchmark::GetPhaseName(EBenchmarkPhase Phase)
{
    switch (Phase)
    {
        case EBenchmarkPhase::Frame:
            return "Frame";
        case EBenchmarkPhase::FixedSteps:
            return "FixedSteps";
        case EBenchmarkPhase::Update:
            return "Update";
        case EBenchmarkPhase::Render:
            return "Render";
        case EBenchmarkPhase::Present:
            return "Present";
        case EBenchmarkPhase::Count:
            break;
    }
    return "";
}

FString MBenchmark::WriteReport(FStringView Program, FStringView Build) const
{
    const double AverageFrame = GetAverage(EBenchmarkPhase::Frame);
    const double SlowestHundredth = GetPercentile(EBenchmarkPhase::Frame, 0.99);
    FString Text = "[Benchmark]\n";
    Text += FString::Format("Program = \"{}\"\nBuild = \"{}\"\nFrames = {}\nWarmUpFrames = {}\n", Program, Build, Measured, WarmUpFrames);
    Text += FString::Format("AverageFps = {:.1f}\nOnePercentLowFps = {:.1f}\n", AverageFrame > 0.0 ? 1000.0 / AverageFrame : 0.0, SlowestHundredth > 0.0 ? 1000.0 / SlowestHundredth : 0.0);
    Text += FString::Format("AverageEntities = {}\nMostEntities = {}\nMostSounds = {}\n", Measured > 0 ? EntitySum / Measured : 0, MostEntities, MostSounds);
    if (!Notes.IsEmpty())
    {
        Text += "\n[Notes]\n";
        for (const FNote& Note : Notes)
        {
            Text += FString::Format("{} = \"{}\"\n", Note.Name, Note.Value);
        }
    }
    for (int32 Phase = 0; Phase < static_cast<int32>(EBenchmarkPhase::Count); ++Phase)
    {
        const EBenchmarkPhase Kind = static_cast<EBenchmarkPhase>(Phase);
        Text += FString::Format("\n[Milliseconds.{}]\nAverage = {:.3f}\nMedian = {:.3f}\nP95 = {:.3f}\nP99 = {:.3f}\nMost = {:.3f}\n", GetPhaseName(Kind), GetAverage(Kind), GetPercentile(Kind, 0.5), GetPercentile(Kind, 0.95), GetPercentile(Kind, 0.99), GetPercentile(Kind, 1.0));
    }
    return Text;
}

FString MBenchmark::GetSummary() const
{
    const double AverageFrame = GetAverage(EBenchmarkPhase::Frame);
    return FString::Format("{} frames at {:.1f} fps: frame {:.2f} ms on average, {:.2f} ms at the 99th percentile; fixed steps {:.2f} ms, update {:.2f} ms, render {:.2f} ms, present {:.2f} ms; up to {} entities and {} sounds.", Measured, AverageFrame > 0.0 ? 1000.0 / AverageFrame : 0.0, AverageFrame,
        GetPercentile(EBenchmarkPhase::Frame, 0.99), GetAverage(EBenchmarkPhase::FixedSteps), GetAverage(EBenchmarkPhase::Update), GetAverage(EBenchmarkPhase::Render), GetAverage(EBenchmarkPhase::Present), MostEntities, MostSounds);
}
