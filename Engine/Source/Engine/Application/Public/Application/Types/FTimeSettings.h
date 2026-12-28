#pragma once

#include "Core/CoreMinimal.h"

// How the application steps time, such as p.TimeScale. The application reads them each frame
struct FTimeSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "p";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Physics";

    /** The full name of TimeScale's setting, for the console */
    static constexpr FStringView TimeScaleName = "p.TimeScale";

    /** Fixed simulation steps per second */
    MPROPERTY(Setting, ReadAtStart, ClampMin(1.0f), Units("Hz"), Tooltip("Fixed simulation steps per second"))
    float FixedStepRate = 60.0f;

    /** The most fixed steps in one frame; simulation time beyond them is dropped */
    MPROPERTY(Setting, Advanced, ClampMin(1), Tooltip("The most fixed steps in one frame, to catch up after a slow frame"))
    int32 MaxStepsPerFrame = 5;

    /** Game time for each second of real time */
    MPROPERTY(Setting, Cheat, ClampMin(0.0f), Units("x"), Tooltip("Game time for each second of real time: 0.5 is half speed, 0 pauses"))
    float TimeScale = 1.0f;
};
