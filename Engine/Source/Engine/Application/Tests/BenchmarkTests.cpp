#include "Benchmark/MBenchmark.h"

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
    const FString Report = Benchmark.WriteReport("Game", "Debug");
    CHECK(Report.Contains("Frames = 4"));
    CHECK(Report.Contains("AverageFps = 250.0"));
    CHECK(Report.Contains("MostEntities = 20"));
    CHECK(Report.Contains("Rocks = \"200\""));
    CHECK_FALSE(Report.Contains("Rocks = \"100\""));
    CHECK(Report.Contains("[Milliseconds.Render]"));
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
}
