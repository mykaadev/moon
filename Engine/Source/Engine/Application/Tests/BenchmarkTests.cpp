#include "Application/MFrameClock.h"
#include "Application/MLoadWait.h"
#include "Benchmark/MBenchmark.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/FGuid.h"
#include "Profiling/ProfilingTypes.h"

#include <doctest/doctest.h>

TEST_CASE("A benchmark measures the frames after its warm-up, and reports them")
{
    MBenchmark Benchmark(4, 2);
    CHECK_FALSE(Benchmark.IsMeasuring());

    // The warm-up's slow frames are not counted
    for (int32 Frame = 0; Frame < 2; ++Frame)
    {
        Benchmark.AddPhase(EBenchmarkPhase::Frame, 100'000'000);
        Benchmark.EndFrame(10, 0, false);
    }
    CHECK(Benchmark.IsMeasuring());

    // 1, 2, 3 and 10 milliseconds; a phase can be added to more than once in a frame
    for (const uint64 Milliseconds : {1, 2, 3, 10})
    {
        Benchmark.AddPhase(EBenchmarkPhase::Frame, Milliseconds * 500'000);
        Benchmark.AddPhase(EBenchmarkPhase::Frame, Milliseconds * 500'000);
        Benchmark.AddPhase(EBenchmarkPhase::Render, 1'000'000);
        Benchmark.EndFrame(20, 3, false);
    }
    CHECK(Benchmark.IsDone());
    CHECK_FALSE(Benchmark.IsMeasuring());
    CHECK(Benchmark.GetMeasuredCount() == 4);
    CHECK(Benchmark.GetAverage(EBenchmarkPhase::Frame) == doctest::Approx(4.0));
    CHECK(Benchmark.GetPercentile(EBenchmarkPhase::Frame, 0.5) == doctest::Approx(2.0));
    CHECK(Benchmark.GetPercentile(EBenchmarkPhase::Frame, 0.75) == doctest::Approx(3.0));
    CHECK(Benchmark.GetPercentile(EBenchmarkPhase::Frame, 1.0) == doctest::Approx(10.0));
    CHECK(Benchmark.GetAverage(EBenchmarkPhase::Render) == doctest::Approx(1.0));

    Benchmark.AddNote("Rocks", "100");
    Benchmark.AddNote("Rocks", "200");
    const FString Report = MBenchmark::WriteReport(Benchmark.GetReport("Game", "Debug"));
    CHECK(Report.Contains("Frames = 4"));
    CHECK(Report.Contains("AverageFps = 250.0"));
    CHECK(Report.Contains("MostEntities = 20"));
    CHECK(Report.Contains("Rocks = \"200\""));
    CHECK_FALSE(Report.Contains("Rocks = \"100\""));
    CHECK(Report.Contains("[Milliseconds.Render]"));

    // The report reads back as it was written
    const FString Path = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("BenchmarkTests-{}.toml", FGuid::NewGuid()));
    REQUIRE(FFileSystem::WriteTextFile(Path, Report).IsOk());
    const TResult<FBenchmarkReport> Read = MBenchmark::ReadReport(Path);
    (void)FFileSystem::DeleteFile(Path);
    REQUIRE(Read.IsOk());
    const FBenchmarkReport& Back = Read.GetValue();
    CHECK(Back.Program == "Game");
    CHECK(Back.Build == "Debug");
    CHECK(Back.Frames == 4);
    CHECK(Back.WarmUpFrames == 2);
    CHECK(Back.AverageFps == doctest::Approx(250.0));
    CHECK(Back.MostEntities == 20);
    CHECK(Back.MostSounds == 3);
    CHECK(Back.bAssetsLoaded);
    REQUIRE(Back.Notes.Num() == 1);
    CHECK(Back.Notes[0].Value == "200");
    CHECK(Back.Times[static_cast<int32>(EBenchmarkPhase::Frame)].Average == doctest::Approx(4.0));
    CHECK(Back.Times[static_cast<int32>(EBenchmarkPhase::Frame)].Most == doctest::Approx(10.0));
    CHECK(Back.Times[static_cast<int32>(EBenchmarkPhase::Render)].P99 == doctest::Approx(1.0));
}

TEST_CASE("A benchmark report with a value missing does not read")
{
    const FString Path = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("BenchmarkTests-{}.toml", FGuid::NewGuid()));
    REQUIRE(FFileSystem::WriteTextFile(Path, "[Benchmark]\nProgram = \"Game\"\n").IsOk());
    const TResult<FBenchmarkReport> Read = MBenchmark::ReadReport(Path);
    (void)FFileSystem::DeleteFile(Path);
    REQUIRE(Read.IsError());
    CHECK(Read.GetError().Message.Contains("Benchmark.Build"));
}

TEST_CASE("A benchmark counts neither warm-up nor measured frames while the run waits for its assets")
{
    const TUniquePtr<MBenchmark> Benchmark = MBenchmark::Create(1.0f, 2.0f);
    REQUIRE(Benchmark.IsValid());
    for (int32 Frame = 0; Frame < 10; ++Frame)
    {
        Benchmark->EndFrame(10, 0, true);
    }

    // Four warm-up frames follow the wait, then the measured ones
    for (int32 Frame = 0; Frame < 4; ++Frame)
    {
        CHECK_FALSE(Benchmark->IsMeasuring());
        Benchmark->EndFrame(10, 0, false);
    }
    CHECK(Benchmark->IsMeasuring());
    Benchmark->SetAssetWait(1.5, true);
    Benchmark->EndFrame(10, 0, false);
    Benchmark->EndFrame(10, 0, false);
    CHECK(Benchmark->IsDone());
    const FBenchmarkReport Report = Benchmark->GetReport("Game", "Debug");
    CHECK(Report.Frames == 2);
    CHECK(Report.bAssetsLoaded);
    CHECK(Report.AssetWaitSeconds == doctest::Approx(1.5));
}

TEST_CASE("A wait for the assets lets the frame that asks for them run, then holds the clock until they load")
{
    constexpr uint64 Second = 1'000'000'000;
    MLoadWait Wait(0, 60 * Second);
    CHECK_FALSE(Wait.IsHolding());

    // Three frames end with assets loading: the clock stands still from the second frame on
    CHECK(Wait.Update(true, Second));
    CHECK(Wait.IsHolding());
    CHECK(Wait.Update(true, 2 * Second));
    CHECK(Wait.Update(true, 3 * Second));
    CHECK_FALSE(Wait.Update(false, 4 * Second));
    CHECK(Wait.IsOver());
    CHECK_FALSE(Wait.IsHolding());
    CHECK_FALSE(Wait.HasTimedOut());
    CHECK(Wait.GetHeldFrames() == 3);
    CHECK(Wait.GetSeconds() == doctest::Approx(4.0));

    // A wait that is over stays over
    CHECK_FALSE(Wait.Update(true, 5 * Second));
    CHECK(Wait.GetHeldFrames() == 3);
}

TEST_CASE("A wait with nothing to load holds no frame, and one past its time limit gives up")
{
    constexpr uint64 Second = 1'000'000'000;
    MLoadWait Quick(0, 60 * Second);
    CHECK_FALSE(Quick.Update(false, Second));
    CHECK(Quick.IsOver());
    CHECK(Quick.GetHeldFrames() == 0);

    MLoadWait Slow(0, 60 * Second);
    CHECK(Slow.Update(true, Second));
    CHECK_FALSE(Slow.Update(true, 61 * Second));
    CHECK(Slow.HasTimedOut());
    CHECK(Slow.GetHeldFrames() == 1);
}

TEST_CASE("A game clock that stands still takes no fixed steps, so work done in fixed steps waits with it")
{
    // While a benchmark waits for its assets, the game's frames last no time at all
    constexpr float FixedDeltaTime = 1.0f / 60.0f;
    MFrameClock Clock;
    for (int32 Frame = 0; Frame < 100; ++Frame)
    {
        CHECK(Clock.TakeFixedSteps(0.0f, FixedDeltaTime, 4) == 0);
    }

    // Once it runs again, each locked frame takes exactly one step
    CHECK(Clock.TakeFixedSteps(FixedDeltaTime, FixedDeltaTime, 4) == 1);
    CHECK(Clock.TakeFixedSteps(FixedDeltaTime, FixedDeltaTime, 4) == 1);
}

TEST_CASE("A benchmark whose assets do not load in time measures, and says so")
{
    const TUniquePtr<MBenchmark> Benchmark = MBenchmark::Create(1.0f, 2.0f);
    REQUIRE(Benchmark.IsValid());
    Benchmark->SetAssetWait(60.0, false);
    CHECK_FALSE(Benchmark->HaveAssetsLoaded());
    CHECK_FALSE(Benchmark->GetReport("Game", "Debug").bAssetsLoaded);
    CHECK(MBenchmark::WriteReport(Benchmark->GetReport("Game", "Debug")).Contains("AssetsLoaded = false"));
}

TEST_CASE("A benchmark report holds the medians of the trace's GPU zones and counters, and reads them back")
{
    // Three frames: GPU.Frame takes 1, 3 and 2 ms, the shadows run twice in a frame, a CPU zone is left out
    TArray<FTraceFrame> Frames;
    for (const uint64 Milliseconds : {1, 3, 2})
    {
        FTraceFrame Frame;
        Frame.Zones.Add({.Name = "GPU.Frame", .StartNanoseconds = 0, .EndNanoseconds = Milliseconds * 1'000'000});
        Frame.Zones.Add({.Name = "GPU.Shadows", .StartNanoseconds = 0, .EndNanoseconds = 500'000});
        Frame.Zones.Add({.Name = "GPU.Shadows", .StartNanoseconds = 0, .EndNanoseconds = 500'000});
        Frame.Zones.Add({.Name = "Render", .StartNanoseconds = 0, .EndNanoseconds = 9'000'000});
        Frame.Counters.Add({.Name = "Render.Triangles", .Value = 10.0});
        Frame.Counters.Add({.Name = "Render.Triangles", .Value = static_cast<double>(Milliseconds) * 100.0});
        Frames.Add(Frame);
    }
    const TArray<FBenchmarkMedian> Medians = MBenchmark::GetTracedMedians(Frames);
    REQUIRE(Medians.Num() == 3);
    CHECK(Medians[0].Name == "GPU.Frame");
    CHECK(Medians[0].Median == doctest::Approx(2.0));
    CHECK(Medians[1].Name == "GPU.Shadows");
    CHECK(Medians[1].Median == doctest::Approx(1.0));
    CHECK(Medians[2].Name == "Render.Triangles");
    CHECK(Medians[2].Median == doctest::Approx(200.0));

    const FBenchmarkReport Report{.Program = "Game", .Build = "Development", .Traced = Medians};
    const FString Text = MBenchmark::WriteReport(Report);
    CHECK(Text.Contains("[Traced]\n\"GPU.Frame\" = 2.000"));
    const FString Path = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("BenchmarkTests-{}.toml", FGuid::NewGuid()));
    REQUIRE(FFileSystem::WriteTextFile(Path, Text).IsOk());
    const TResult<FBenchmarkReport> Read = MBenchmark::ReadReport(Path);
    (void)FFileSystem::DeleteFile(Path);
    REQUIRE(Read.IsOk());
    REQUIRE(Read->Traced.Num() == 3);
    CHECK(Read->Traced[2].Name == "Render.Triangles");
    CHECK(Read->Traced[2].Median == doctest::Approx(200.0));
}
