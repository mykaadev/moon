#pragma once

#include "CoreMinimal.h"

// The platform's clocks: a steady clock for frame times and waiting, and the local date for file names
//
//     const uint64 Start = FPlatformTime::GetNanoseconds();
//     const double Seconds = FPlatformTime::GetSecondsSince(Start);
class FPlatformTime final
{
public: // Functions
    FPlatformTime() = delete;

    /** Nanoseconds of a steady clock that starts with the platform layer */
    [[nodiscard]] static uint64 GetNanoseconds();

    /** Seconds from Start, a time of GetNanoseconds, to now */
    [[nodiscard]] static double GetSecondsSince(uint64 Start);

    /** Waits Milliseconds before it returns */
    static void Sleep(uint32 Milliseconds);

    /** The local date and time as text that a file name can hold, such as "2026-12-06 14-05-09" */
    [[nodiscard]] static FString GetFileTimeStamp();
};
