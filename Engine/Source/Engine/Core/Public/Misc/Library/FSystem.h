#pragma once

#include "CoreTypes.h"
#include "Strings/FString.h"

// A moment as the local calendar and clock show it
struct FLocalTime
{
    /** The year, such as 2026 */
    int32 Year = 1970;

    /** The month, 1 to 12 */
    int32 Month = 1;

    /** The day of the month, 1 to 31 */
    int32 Day = 1;

    /** The hour, 0 to 23 */
    int32 Hour = 0;

    /** The minute, 0 to 59 */
    int32 Minute = 0;

    /** The second, 0 to 60 */
    int32 Second = 0;

    /** Calendar days from 1970-01-01 to this date; two moments' difference counts the midnights between them */
    int64 DayNumber = 0;
};

// What the operating system tells the program: clocks, the local calendar, threads and the environment
//
//     const uint64 Start = FSystem::GetMonotonicNanoseconds();
//     const FLocalTime Now = FSystem::ToLocalTime(FSystem::GetUnixSeconds());
class FSystem final
{
public: // Functions
    FSystem() = delete;

    /** A clock that never goes back, in nanoseconds since a fixed moment such as the machine's start */
    [[nodiscard]] static uint64 GetMonotonicNanoseconds();

    /** Seconds from Start, an earlier reading of GetMonotonicNanoseconds, to now */
    [[nodiscard]] static double GetSecondsSince(uint64 Start);

    /** The wall-clock time in whole seconds since 1970-01-01 UTC */
    [[nodiscard]] static int64 GetUnixSeconds();

    /** UnixSeconds in the local time zone */
    [[nodiscard]] static FLocalTime ToLocalTime(int64 UnixSeconds);

    /** The local time now, written to fit in a file name and sort by time: 2026-12-08 14-05-09 */
    [[nodiscard]] static FString GetLocalFileStamp();

    /** Pauses the calling thread for at least Seconds */
    static void Sleep(double Seconds);

    /** Lets other threads run on this core for the rest of the calling thread's time slice */
    static void YieldThread();

    /** A number that names the calling thread, different for every thread alive at once */
    [[nodiscard]] static uint64 GetCurrentThreadId();

    /** The number of threads the machine runs at once, at least 1 */
    [[nodiscard]] static int32 GetLogicalCoreCount();

    /** The value of the environment variable Name, empty when it is not set */
    [[nodiscard]] static FString GetEnvironmentValue(FStringView Name);
};
