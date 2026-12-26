#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Core/Profiling/Objects/MTraceScope.h"

#include <doctest/doctest.h>

// Helpers for the tests in this file
class LTraceTestLibrary final
{
public: // Functions
    LTraceTestLibrary() = delete;
};

TEST_CASE("Zones are recorded with their nesting in the frame they ran in")
{
    LTraceLibrary::SetRecording(true);
    LTraceLibrary::Clear();
    LTraceLibrary::BeginFrame();
    {
        const MTraceScope Outer("Outer");
        const MTraceScope Inner("Inner");
    }
    LTraceLibrary::Counter("Sprites", 12.0);
    LTraceLibrary::BeginFrame();

    FTraceFrame Recorded;
    LTraceLibrary::ReadFrames([&Recorded](TArrayView<const FTraceFrame> Frames)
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
