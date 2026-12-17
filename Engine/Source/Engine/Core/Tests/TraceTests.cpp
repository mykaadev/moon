#include "Logging/Library/FLog.h"
#include "Profiling/Library/FTrace.h"
#include "Profiling/MTraceScope.h"

#include <doctest/doctest.h>

// Helpers for the tests in this file
class FTraceTest final
{
public: // Functions
    FTraceTest() = delete;

    /** Builds a zone from times in milliseconds */
    [[nodiscard]] static FTraceZone MakeZone(const char* Name, double StartMilliseconds, double EndMilliseconds, int32 Depth, int32 Thread = 0)
    {
        return FTraceZone(Name, static_cast<uint64>(StartMilliseconds * 1.0e6), static_cast<uint64>(EndMilliseconds * 1.0e6), Depth, Thread);
    }
};

// The expected times are worked out by hand from the zones: exclusive time is the zone's
// time minus the time of the zones one level deeper inside it, on the same thread
TEST_CASE("Frame timers sum inclusive and exclusive time per zone name")
{
    FTraceFrame Frame;
    Frame.StartNanoseconds = 0;
    Frame.EndNanoseconds = 10000000;
    Frame.Zones = {
        FTraceTest::MakeZone("Update", 1.0, 4.0, 1),
        FTraceTest::MakeZone("Draw", 5.5, 6.5, 2),
        FTraceTest::MakeZone("Draw", 7.0, 8.0, 2),
        FTraceTest::MakeZone("Render", 5.0, 9.0, 1),
        FTraceTest::MakeZone("Frame", 0.0, 10.0, 0),
        FTraceTest::MakeZone("Load", 2.0, 6.0, 0, 1),
    };
    CHECK(Frame.GetMilliseconds() == doctest::Approx(10.0));

    const TArray<FTraceTimer> Timers = FTrace::ComputeTimers(Frame);
    REQUIRE(Timers.Num() == 5);
    CHECK(Timers[0].Name == "Frame");
    CHECK(Timers[0].InclusiveMilliseconds == doctest::Approx(10.0));
    CHECK(Timers[0].ExclusiveMilliseconds == doctest::Approx(3.0));
    CHECK(Timers[1].Name == "Render");
    CHECK(Timers[1].ExclusiveMilliseconds == doctest::Approx(2.0));
    CHECK(Timers[2].Name == "Load");
    CHECK(Timers[2].ExclusiveMilliseconds == doctest::Approx(4.0));
    CHECK(Timers[3].Name == "Update");
    CHECK(Timers[4].Name == "Draw");
    CHECK(Timers[4].Count == 2);
    CHECK(Timers[4].InclusiveMilliseconds == doctest::Approx(2.0));
    CHECK(Timers[4].MaxMilliseconds == doctest::Approx(1.0));
}

TEST_CASE("Zones are recorded with their nesting in the frame they ran in")
{
    FTrace::SetRecording(true);
    FTrace::Clear();
    FTrace::BeginFrame();
    {
        const MTraceScope Outer("Outer");
        const MTraceScope Inner("Inner");
    }
    FTrace::Counter("Sprites", 12.0);
    FTrace::BeginFrame();

    FTraceFrame Recorded;
    FTrace::ReadFrames([&Recorded](TArrayView<const FTraceFrame> Frames)
    {
        REQUIRE(!Frames.IsEmpty());
        Recorded = Frames[Frames.Num() - 1];
    });
    REQUIRE(Recorded.Zones.Num() == 2);
    CHECK(FStringView(Recorded.Zones[0].Name) == "Inner");
    CHECK(Recorded.Zones[0].Depth == 1);
    CHECK(FStringView(Recorded.Zones[1].Name) == "Outer");
    CHECK(Recorded.Zones[1].Depth == 0);
    CHECK(Recorded.Zones[1].StartNanoseconds <= Recorded.Zones[0].StartNanoseconds);
    CHECK(Recorded.Zones[1].EndNanoseconds >= Recorded.Zones[0].EndNanoseconds);
    REQUIRE(Recorded.Counters.Num() == 1);
    CHECK(Recorded.Counters[0].Value == doctest::Approx(12.0));
}

TEST_CASE("Channels that are off record nothing, and log lines land in their frame")
{
    static constexpr FLogCategory LogTraceTest = FLogCategory("TraceTest");
    FTrace::SetRecording(true);
    FTrace::Clear();
    FTrace::BeginFrame();
    FTrace::SetChannel(ETraceChannel::Cpu, false);
    {
        const MTraceScope Skipped("Skipped");
    }
    FTrace::SetChannel(ETraceChannel::Cpu, true);
    FTrace::SetChannel(ETraceChannel::Counters, false);
    FTrace::Counter("Sprites", 3.0);
    FTrace::SetChannel(ETraceChannel::Counters, true);
    FLog::Warning(LogTraceTest, "Kept");
    FTrace::SetChannel(ETraceChannel::Log, false);
    FLog::Info(LogTraceTest, "Dropped");
    FTrace::SetChannel(ETraceChannel::Log, true);
    FTrace::BeginFrame();

    FTraceFrame Recorded;
    FTrace::ReadFrames([&Recorded](TArrayView<const FTraceFrame> Frames)
    {
        REQUIRE(!Frames.IsEmpty());
        Recorded = Frames[Frames.Num() - 1];
    });
    CHECK(Recorded.Zones.IsEmpty());
    CHECK(Recorded.Counters.IsEmpty());
#if ENGINE_BUILD_SHIPPING
    CHECK(Recorded.Messages.IsEmpty());
#else
    REQUIRE(Recorded.Messages.Num() == 1);
    CHECK(Recorded.Messages[0].Category == "TraceTest");
    CHECK(Recorded.Messages[0].Level == ELogLevel::Warning);
    CHECK(Recorded.Messages[0].Text == "Kept");
#endif
}
