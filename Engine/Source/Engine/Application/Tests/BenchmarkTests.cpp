#include "Application/MFrameClock.h"
#include "Benchmark/MBenchmark.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/FGuid.h"
#include "Misc/Library/FSystem.h"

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

TEST_CASE("A benchmark waits for the assets before its warm-up")
{
    const TUniquePtr<MBenchmark> Benchmark = MBenchmark::Create(1.0f, 2.0f);
    REQUIRE(Benchmark.IsValid());
    CHECK(Benchmark->IsWaitingForAssets());

    // Frames while the assets load are neither warm-up nor measured
    for (int32 Frame = 0; Frame < 10; ++Frame)
    {
        Benchmark->EndFrame(10, 0, true);
    }
    CHECK(Benchmark->IsWaitingForAssets());

    // The first frame with every asset loaded ends the wait; four warm-up frames follow
    Benchmark->EndFrame(10, 0, false);
    CHECK_FALSE(Benchmark->IsWaitingForAssets());
    for (int32 Frame = 0; Frame < 4; ++Frame)
    {
        CHECK_FALSE(Benchmark->IsMeasuring());
        Benchmark->EndFrame(10, 0, true);
    }
    CHECK(Benchmark->IsMeasuring());

    // Only frames after the warm-up count, and the report tells how long the wait was
    Benchmark->EndFrame(10, 0, false);
    Benchmark->EndFrame(10, 0, false);
    CHECK(Benchmark->IsDone());
    const FBenchmarkReport Report = Benchmark->GetReport("Game", "Debug");
    CHECK(Report.Frames == 2);
    CHECK(Report.bAssetsLoaded);
    CHECK(MBenchmark::WriteReport(Report).Contains("AssetWaitSeconds = "));
}

TEST_CASE("A benchmark's wait for the assets counts from its making, so loads before the first frame count")
{
    const TUniquePtr<MBenchmark> Benchmark = MBenchmark::Create(1.0f, 2.0f);
    REQUIRE(Benchmark.IsValid());
    FSystem::Sleep(0.02);
    Benchmark->EndFrame(10, 0, false);
    CHECK(Benchmark->GetReport("Game", "Debug").AssetWaitSeconds >= 0.02);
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
    const TUniquePtr<MBenchmark> Benchmark = MBenchmark::Create(1.0f, 2.0f, 0.0);
    REQUIRE(Benchmark.IsValid());
    Benchmark->EndFrame(10, 0, true);
    Benchmark->EndFrame(10, 0, true);
    CHECK_FALSE(Benchmark->IsWaitingForAssets());
    CHECK_FALSE(Benchmark->HaveAssetsLoaded());
    CHECK_FALSE(Benchmark->GetReport("Game", "Debug").bAssetsLoaded);
    CHECK(MBenchmark::WriteReport(Benchmark->GetReport("Game", "Debug")).Contains("AssetsLoaded = false"));
}
