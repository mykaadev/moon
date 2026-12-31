#include "Application/Objects/MFrameClock.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("A frame limit holds its rate, and a slow frame is not made up for")
{
    MFrameClock Clock;
    Clock.Start();
    Clock.WaitForRate(100);

    // Ten frames of 10 ms, counted from the first
    uint64 Start = LSystemLibrary::GetMonotonicNanoseconds();
    for (int32 Frame = 0; Frame < 10; ++Frame)
    {
        Clock.WaitForRate(100);
    }
    CHECK(LSystemLibrary::GetSecondsSince(Start) > 0.085);

    // After a slow frame at most one comes at once, then the rate holds again
    LSystemLibrary::Sleep(0.1);
    Start = LSystemLibrary::GetMonotonicNanoseconds();
    for (int32 Frame = 0; Frame < 5; ++Frame)
    {
        Clock.WaitForRate(100);
    }
    CHECK(LSystemLibrary::GetSecondsSince(Start) > 0.025);
}
