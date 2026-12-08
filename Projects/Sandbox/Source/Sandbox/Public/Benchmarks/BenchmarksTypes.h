#pragma once

#include "CoreMinimal.h"

// What one scene's benchmark measured, read from its report
struct FSceneBenchmark final
{
    /** The scene's path, written Feature/Name */
    FString Scene;

    /** True when the scene's run ended well and wrote its report */
    bool bPassed = false;

    /** Frames per second, on average */
    double AverageFps = 0.0;

    /** Frames per second of the slowest one frame in a hundred */
    double OnePercentLowFps = 0.0;

    /** The average frame, in milliseconds */
    double FrameMs = 0.0;

    /** The frame time that 99 frames in a hundred stay within, in milliseconds */
    double FrameP99Ms = 0.0;

    /** The fixed steps' average share of a frame, in milliseconds */
    double FixedStepsMs = 0.0;

    /** The update's average share of a frame, in milliseconds */
    double UpdateMs = 0.0;

    /** The drawing's average share of a frame, in milliseconds */
    double RenderMs = 0.0;

    /** The hand-over to the display's average share of a frame, in milliseconds */
    double PresentMs = 0.0;

    /** The most entities in a measured frame */
    int64 MostEntities = 0;

    /** The most sounds playing in a measured frame */
    int64 MostSounds = 0;

    /** How long the scene's assets took to load before the run, in seconds */
    double LoadSeconds = 0.0;
};
