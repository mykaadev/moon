#pragma once

#include "CoreMinimal.h"
#include "Settings/MSettings.h"

// The engine's own settings of an application, each a handle into its settings
struct FEngineSettings final
{
    /** p.FixedStepRate: fixed steps per second, read at start */
    TSetting<float> FixedStepRate;

    /** p.MaxStepsPerFrame: the most fixed steps in one frame */
    TSetting<int32> MaxSteps;

    /** p.TimeScale: game time for each second of real time, a cheat */
    TSetting<float> TimeScale;

    /** log.Level: the least important log messages that are written */
    TSetting<FString> LogLevel;

    /** debug.Show: the debug drawing categories that are on, separated by commas */
    TSetting<FString> DebugShow;
};
