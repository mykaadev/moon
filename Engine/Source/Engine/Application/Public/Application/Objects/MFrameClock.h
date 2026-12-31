#pragma once

#include "Core/CoreMinimal.h"

// Keeps frame loop time: frame seconds, frames per second and fixed steps
class MFrameClock final
{
public: // Functions
    /** Starts the clock now: the run's first frame begins here */
    void Start();

    /** Waits until a frame that begins now keeps to MaxRate frames per second; 0 for no limit */
    void WaitForRate(int32 MaxRate);

    /** Moves the frame's start to now, so a pause never arrives as one long frame */
    void Skip();

    /** Begins a frame and returns its seconds: real time, or FixedDeltaTime while bLockedStep */
    [[nodiscard]] float BeginFrame(bool bLockedStep, float FixedDeltaTime);

    /** Counts the frame that ends */
    void EndFrame() { ++FrameCount; }

    /** Takes up to MaxSteps fixed steps from DeltaTime; returns how many */
    [[nodiscard]] int32 TakeFixedSteps(float DeltaTime, float FixedDeltaTime, int32 MaxSteps);

    /** Frames completed since the clock started */
    [[nodiscard]] uint64 GetFrameCount() const { return FrameCount; }

    /** Seconds of real time since the clock started */
    [[nodiscard]] double GetRunSeconds() const;

    /** Frames per second, measured over the last half second; 0 until the first half second has passed */
    [[nodiscard]] float GetFrameRate() const { return FrameRate; }

    /** The seconds the fixed steps have not covered yet, under one step */
    [[nodiscard]] float GetFixedStepRemainder() const { return FixedStepRemainder; }

private: // Variables
    /** Longest frame, in seconds */
    static constexpr float MaxDeltaTime = 0.25f;

    /** Seconds over which the frame rate is measured */
    static constexpr float FrameRateWindow = 0.5f;

    /** When the clock started, in nanoseconds of the system's steady clock */
    uint64 StartTime = 0;

    /** When the last frame began, in nanoseconds of the system's steady clock */
    uint64 FrameTime = 0;

    /** When the next frame may begin while there is a limit, in nanoseconds of the system's steady clock */
    uint64 NextFrameTime = 0;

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
