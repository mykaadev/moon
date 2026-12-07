#pragma once

#include "CoreMinimal.h"

// Keeps the time of a frame loop: the seconds of each frame, the frames per second, and the fixed
// steps the frames add up to
//
//     const float DeltaTime = Clock.BeginFrame(bLockedStep, FixedDeltaTime);
//     const int32 Steps = Clock.TakeFixedSteps(DeltaTime, FixedDeltaTime, MaxSteps);
class MFrameClock final
{
public: // Functions
    /** Starts the clock now: the run's first frame begins here */
    void Start();

    /** Moves the frame's start to now, so a pause, such as a minimized window, never arrives as one long frame */
    void Skip();

    /** Begins a frame and returns its seconds: the real time since the last one, or FixedDeltaTime while bLockedStep; also counts the frame rate */
    [[nodiscard]] float BeginFrame(bool bLockedStep, float FixedDeltaTime);

    /** Counts the frame that ends */
    void EndFrame() { ++FrameCount; }

    /** Adds DeltaTime to the time the fixed steps have not covered yet, and takes from it the fixed steps it covers, at most MaxSteps; whole steps beyond those are dropped. Returns how many it took */
    [[nodiscard]] int32 TakeFixedSteps(float DeltaTime, float FixedDeltaTime, int32 MaxSteps);

    /** Frames completed since the clock started */
    [[nodiscard]] uint64 GetFrameCount() const { return FrameCount; }

    /** Seconds of real time since the clock started */
    [[nodiscard]] double GetRunSeconds() const;

    /** Frames per second, measured over the last half second; 0 until the first half second has passed */
    [[nodiscard]] float GetFrameRate() const { return FrameRate; }

    /** The seconds the fixed steps have not covered yet, less than one step; final for the frame as soon as TakeFixedSteps returns */
    [[nodiscard]] float GetFixedStepRemainder() const { return FixedStepRemainder; }

private: // Variables
    /** Longest frame, in seconds. Longer pauses, such as a breakpoint, would otherwise arrive as one huge step */
    static constexpr float MaxDeltaTime = 0.25f;

    /** Seconds over which the frame rate is measured */
    static constexpr float FrameRateWindow = 0.5f;

    /** When the clock started, in nanoseconds of the system's steady clock */
    uint64 StartTime = 0;

    /** When the last frame began, in nanoseconds of the system's steady clock */
    uint64 FrameTime = 0;

    /** Frames completed since the clock started */
    uint64 FrameCount = 0;

    /** Frames per second, measured over the last window */
    float FrameRate = 0.0f;

    /** Frames counted in the current frame-rate window */
    int32 WindowFrames = 0;

    /** Seconds counted in the current frame-rate window */
    float WindowTime = 0.0f;

    /** Simulation time not yet covered by a fixed step, in seconds */
    float FixedStepRemainder = 0.0f;
};
