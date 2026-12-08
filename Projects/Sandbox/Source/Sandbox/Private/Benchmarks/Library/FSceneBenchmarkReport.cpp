#include "Benchmarks/Library/FSceneBenchmarkReport.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Toml/FTomlNode.h"
#include "Json/Library/FJsonWriter.h"

TResult<FSceneBenchmark> FSceneBenchmarkReport::Read(FStringView Path)
{
    const TResult<FTomlNode> Report = FTomlNode::ReadFile(Path);
    if (Report.IsError())
    {
        return Report.GetError();
    }
    const FTomlNode& Root = Report.GetValue();
    const TOptional<FString> Scene = Root.AtPath("Notes.Scene").GetString();
    if (!Scene.IsSet())
    {
        return MakeError("The benchmark report '{}' names no scene.", Path);
    }
    const auto Number = [&Root](FStringView Key)
    {
        return Root.AtPath(Key).GetNumber().Get(0.0);
    };
    return FSceneBenchmark{
        .Scene = Scene.GetValue(),
        .bPassed = true,
        .AverageFps = Number("Benchmark.AverageFps"),
        .OnePercentLowFps = Number("Benchmark.OnePercentLowFps"),
        .FrameMs = Number("Milliseconds.Frame.Average"),
        .FrameP99Ms = Number("Milliseconds.Frame.P99"),
        .FixedStepsMs = Number("Milliseconds.FixedSteps.Average"),
        .UpdateMs = Number("Milliseconds.Update.Average"),
        .RenderMs = Number("Milliseconds.Render.Average"),
        .PresentMs = Number("Milliseconds.Present.Average"),
        .MostEntities = Root.AtPath("Benchmark.MostEntities").GetInteger().Get(0),
        .MostSounds = Root.AtPath("Benchmark.MostSounds").GetInteger().Get(0),
        .LoadSeconds = Number("Benchmark.AssetWaitSeconds"),
    };
}

TArray<FSceneBenchmark> FSceneBenchmarkReport::ReadFolder(FStringView Folder)
{
    const FString Directory = FFileSystem::IsFile(Folder) ? FPath::GetDirectory(Folder) : FString(Folder);
    TArray<FSceneBenchmark> Results;
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Directory);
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

FString FSceneBenchmarkReport::GetFileName(FStringView Scene)
{
    return FString(Scene).Replace("/", ".") + ".toml";
}

TOptional<double> FSceneBenchmarkReport::GetChange(const FSceneBenchmark& Result, TArrayView<const FSceneBenchmark> Earlier)
{
    for (const FSceneBenchmark& Before : Earlier)
    {
        if (Before.Scene == Result.Scene && Before.bPassed && Result.bPassed && Before.FrameMs > 0.0)
        {
            return (Result.FrameMs / Before.FrameMs - 1.0) * 100.0;
        }
    }
    return {};
}

FString FSceneBenchmarkReport::WriteMarkdown(
    TArrayView<const FSceneBenchmark> Results, TArrayView<const FSceneBenchmark> Earlier, FStringView Heading)
{
    FString Text = FString::Format("# Sandbox benchmarks\n\n{}\n\n", Heading);
    Text += "| Scene | FPS | 1% low FPS | Frame ms | P99 ms | Fixed steps ms | Update ms | Render ms | Present ms | Entities | "
            "Sounds | Load s | Change |\n";
    Text += "| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |\n";
    for (const FSceneBenchmark& Result : Results)
    {
        if (!Result.bPassed)
        {
            Text += FString::Format("| {} | failed | | | | | | | | | | | |\n", Result.Scene);
            continue;
        }
        const TOptional<double> Change = GetChange(Result, Earlier);
        const FString ChangeText = Change.IsSet() ? FString::Format("{:+.1f}%", Change.GetValue()) : FString("");
        Text += FString::Format("| {} | {:.1f} | {:.1f} | {:.2f} | {:.2f} | {:.2f} | {:.2f} | {:.2f} | {:.2f} | {} | {} | {:.2f} | {} |\n",
            Result.Scene, Result.AverageFps, Result.OnePercentLowFps, Result.FrameMs, Result.FrameP99Ms, Result.FixedStepsMs,
            Result.UpdateMs, Result.RenderMs, Result.PresentMs, Result.MostEntities, Result.MostSounds, Result.LoadSeconds,
            ChangeText);
    }
    return Text;
}

FString FSceneBenchmarkReport::WriteJson(
    TArrayView<const FSceneBenchmark> Results, TArrayView<const FSceneBenchmark> Earlier, FStringView Heading)
{
    TArray<FString> Scenes;
    for (const FSceneBenchmark& Result : Results)
    {
        const TOptional<double> Change = GetChange(Result, Earlier);
        const FJsonField Fields[] = {
            {"Scene", FJsonWriter::String(Result.Scene)},
            {"Passed", FJsonWriter::Bool(Result.bPassed)},
            {"AverageFps", FJsonWriter::Number(Result.AverageFps)},
            {"OnePercentLowFps", FJsonWriter::Number(Result.OnePercentLowFps)},
            {"FrameMs", FJsonWriter::Number(Result.FrameMs)},
            {"FrameP99Ms", FJsonWriter::Number(Result.FrameP99Ms)},
            {"FixedStepsMs", FJsonWriter::Number(Result.FixedStepsMs)},
            {"UpdateMs", FJsonWriter::Number(Result.UpdateMs)},
            {"RenderMs", FJsonWriter::Number(Result.RenderMs)},
            {"PresentMs", FJsonWriter::Number(Result.PresentMs)},
            {"MostEntities", FJsonWriter::Integer(Result.MostEntities)},
            {"MostSounds", FJsonWriter::Integer(Result.MostSounds)},
            {"LoadSeconds", FJsonWriter::Number(Result.LoadSeconds)},
            {"FrameChangePercent", Change.IsSet() ? FJsonWriter::Number(Change.GetValue()) : FJsonWriter::Null()},
        };
        Scenes.Add(FJsonWriter::Object(Fields));
    }
    const FJsonField Report[] = {
        {"Heading", FJsonWriter::String(Heading)},
        {"Scenes", FJsonWriter::Array(Scenes)},
    };
    return FJsonWriter::Object(Report) + "\n";
}

TArray<FString> FSceneBenchmarkReport::WriteChanges(TArrayView<const FSceneBenchmark> Results, TArrayView<const FSceneBenchmark> Earlier)
{
    TArray<FString> Lines;
    for (const FSceneBenchmark& Result : Results)
    {
        const TOptional<double> Change = GetChange(Result, Earlier);
        if (!Change.IsSet())
        {
            continue;
        }
        // A change implies a run before of the same scene
        const double Before = Result.FrameMs / (1.0 + Change.GetValue() / 100.0);
        Lines.Add(FString::Format(
            "{}: {:.2f} ms before, {:.2f} ms now, {:+.1f}%", Result.Scene, Before, Result.FrameMs, Change.GetValue()));
    }
    return Lines;
}
