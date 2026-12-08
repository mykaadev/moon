#pragma once

#include "CoreMinimal.h"

// Holds a run's game clock while its assets load, up to a time limit, so a benchmark or a
// golden-image test reaches the same state on every run however long the loads take. The frame
// that asks for the assets runs; the clock stands still from the next one until they have loaded
//
//     MLoadWait Wait(FSystem::GetMonotonicNanoseconds());
//     const bool bStill = Wait.IsHolding();
//     Wait.Update(Application.IsLoading(), FSystem::GetMonotonicNanoseconds());
class MLoadWait final
{
public: // Functions
    /** A wait that began at the steady time Start and gives up after MaxNanoseconds */
    explicit MLoadWait(uint64 InStart, uint64 InMaxNanoseconds = DefaultMaxNanoseconds);

    /** Ends a frame at the steady time Now, with assets still loading or not; true while the clock stands still for them */
    bool Update(bool bLoading, uint64 Now);

    /** True while the game's clock stands still */
    [[nodiscard]] bool IsHolding() const { return bHolding; }

    /** True once the assets have loaded or the wait gave up */
    [[nodiscard]] bool IsOver() const { return bOver; }

    /** True when the wait gave up with assets still loading */
    [[nodiscard]] bool HasTimedOut() const { return bTimedOut; }

    /** The frames that ran with the clock standing still */
    [[nodiscard]] uint64 GetHeldFrames() const { return HeldFrames; }

    /** How long the wait lasted, in seconds; 0 until it is over */
    [[nodiscard]] double GetSeconds() const { return Seconds; }

public: // Variables
    /** The longest wait, in nanoseconds. A time, not a frame count: frames without a window can be far quicker than a load in a slow build */
    static constexpr uint64 DefaultMaxNanoseconds = 60'000'000'000;

private: // Variables
    /** When the wait began, on the system's steady clock */
    uint64 Start = 0;

    /** The longest wait, in nanoseconds */
    uint64 MaxNanoseconds = 0;

    /** The frames that ran with the clock standing still */
    uint64 HeldFrames = 0;

    /** How long the wait lasted, in seconds */
    double Seconds = 0.0;

    /** True while the clock stands still */
    bool bHolding = false;

    /** True once the wait has ended */
    bool bOver = false;

    /** True when the wait gave up */
    bool bTimedOut = false;
};
