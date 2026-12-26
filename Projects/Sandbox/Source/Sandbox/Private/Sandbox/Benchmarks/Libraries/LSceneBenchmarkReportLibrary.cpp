#include "Sandbox/Benchmarks/Libraries/LSceneBenchmarkReportLibrary.h"

#include "Application/Benchmark/Objects/MBenchmark.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"

TResult<FSceneBenchmark> LSceneBenchmarkReportLibrary::Read(FStringView Path)
{
    TResult<FBenchmarkReport> Report = MBenchmark::ReadReport(Path);
    if (Report.IsError())
    {
        return Report.GetError();
    }
    FSceneBenchmark Result;
    Result.Report = Report.StealValue();
    for (const FBenchmarkNote& Note : Result.Report.Notes)
    {
        if (Note.Name == "Scene")
        {
            Result.Scene = Note.Value;
        }
    }
    if (Result.Scene.IsEmpty())
    {
        return MakeError("The benchmark report '{}' names no scene.", Path);
    }
    if (!Result.Report.bAssetsLoaded)
    {
        Result.Failure = FString::Format("assets still loading after {:.0f} s", Result.Report.AssetWaitSeconds);
    }
    return Result;
}

TArray<FSceneBenchmark> LSceneBenchmarkReportLibrary::ReadFolder(FStringView Folder)
{
    TArray<FSceneBenchmark> Results;
    const TResult<TArray<FString>> Files = LFileSystemLibrary::ListFiles(Folder);
    if (Files.IsError())
    {
        return Results;
    }
    for (const FString& File : Files.GetValue())
    {
        if (!File.EndsWith(".toml"))
        {
            continue;
        }
        if (TResult<FSceneBenchmark> Result = Read(File); Result.IsOk())
        {
            Results.Add(Result.StealValue());
        }
    }
    return Results;
}

FString LSceneBenchmarkReportLibrary::GetFileName(FStringView Scene)
{
    return FString(Scene).Replace("/", ".") + ".toml";
}

double LSceneBenchmarkReportLibrary::GetFrameMs(const FSceneBenchmark& Result)
{
    return Result.Report.Times[static_cast<int32>(EBenchmarkPhase::Frame)].Average;
}

const FSceneBenchmark* LSceneBenchmarkReportLibrary::FindEarlier(const FSceneBenchmark& Result, TArrayView<const FSceneBenchmark> Earlier)
{
    if (!Result.Failure.IsEmpty())
    {
        return nullptr;
    }
    for (const FSceneBenchmark& Before : Earlier)
    {
        if (Before.Scene == Result.Scene && Before.Failure.IsEmpty() && GetFrameMs(Before) > 0.0)
        {
            return &Before;
        }
    }
    return nullptr;
}

double LSceneBenchmarkReportLibrary::GetChange(const FSceneBenchmark& Now, const FSceneBenchmark& Before)
{
    return (GetFrameMs(Now) / GetFrameMs(Before) - 1.0) * 100.0;
}

FString LSceneBenchmarkReportLibrary::WriteMarkdown(
    TArrayView<const FSceneBenchmark> Results, TArrayView<const FSceneBenchmark> Earlier, FStringView Heading)
{
    FString Text = FString::Format("# Sandbox benchmarks\n\n{}\n\n", Heading);
    Text += "| Scene | FPS | 1% low FPS | Frame ms | P99 ms | Fixed steps ms | Update ms | Render ms | Present ms | Entities | "
            "Sounds | Asset wait s | Change |\n";
    Text += "| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |\n";
    for (const FSceneBenchmark& Result : Results)
    {
        if (!Result.Failure.IsEmpty())
        {
            Text += FString::Format("| {} | failed: {} | | | | | | | | | | | |\n", Result.Scene, Result.Failure);
            continue;
        }
        const FBenchmarkReport& Report = Result.Report;
        const FBenchmarkTimes* const Times = Report.Times;
        const FSceneBenchmark* const Before = FindEarlier(Result, Earlier);
        const FString Change = Before != nullptr ? FString::Format("{:+.1f}%", GetChange(Result, *Before)) : FString();
        Text += FString::Format("| {} | {:.1f} | {:.1f} | {:.2f} | {:.2f} | {:.2f} | {:.2f} | {:.2f} | {:.2f} | {} | {} | {:.2f} | {} |\n",
            Result.Scene, Report.AverageFps, Report.OnePercentLowFps, Times[static_cast<int32>(EBenchmarkPhase::Frame)].Average,
            Times[static_cast<int32>(EBenchmarkPhase::Frame)].P99, Times[static_cast<int32>(EBenchmarkPhase::FixedSteps)].Average,
            Times[static_cast<int32>(EBenchmarkPhase::Update)].Average, Times[static_cast<int32>(EBenchmarkPhase::Render)].Average,
            Times[static_cast<int32>(EBenchmarkPhase::Present)].Average, Report.MostEntities, Report.MostSounds, Report.AssetWaitSeconds,
            Change);
    }
    return Text;
}

TArray<FString> LSceneBenchmarkReportLibrary::WriteChanges(TArrayView<const FSceneBenchmark> Results, TArrayView<const FSceneBenchmark> Earlier)
{
    TArray<FString> Lines;
    for (const FSceneBenchmark& Result : Results)
    {
        if (const FSceneBenchmark* const Before = FindEarlier(Result, Earlier))
        {
            Lines.Add(FString::Format("{}: {:.2f} ms before, {:.2f} ms now, {:+.1f}%", Result.Scene, GetFrameMs(*Before), GetFrameMs(Result),
                GetChange(Result, *Before)));
        }
    }
    return Lines;
}
