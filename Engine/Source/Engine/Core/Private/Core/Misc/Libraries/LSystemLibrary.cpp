#include "Core/Misc/Libraries/LSystemLibrary.h"

#include "Core/Strings/Libraries/LWideTextLibrary.h"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <thread>

#if defined(_WIN32)
    #include <windows.h>
#else
    #include <fstream>
    #include <string>
#endif

uint64 LSystemLibrary::GetMonotonicNanoseconds()
{
    const std::chrono::steady_clock::duration SinceStart = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64>(std::chrono::duration_cast<std::chrono::nanoseconds>(SinceStart).count());
}

double LSystemLibrary::GetSecondsSince(uint64 Start)
{
    return static_cast<double>(GetMonotonicNanoseconds() - Start) / 1.0e9;
}

int64 LSystemLibrary::GetUnixSeconds()
{
    const std::chrono::system_clock::duration SinceEpoch = std::chrono::system_clock::now().time_since_epoch();
    return static_cast<int64>(std::chrono::duration_cast<std::chrono::seconds>(SinceEpoch).count());
}

FLocalTime LSystemLibrary::ToLocalTime(int64 UnixSeconds)
{
    const std::time_t Time = static_cast<std::time_t>(UnixSeconds);
    std::tm Local;
#if defined(_WIN32)
    localtime_s(&Local, &Time);
#else
    localtime_r(&Time, &Local);
#endif
    const std::chrono::year_month_day Date = std::chrono::year_month_day(std::chrono::year(Local.tm_year + 1900), std::chrono::month(static_cast<unsigned>(Local.tm_mon + 1)),
        std::chrono::day(static_cast<unsigned>(Local.tm_mday)));
    FLocalTime Result;
    Result.Year = Local.tm_year + 1900;
    Result.Month = Local.tm_mon + 1;
    Result.Day = Local.tm_mday;
    Result.Hour = Local.tm_hour;
    Result.Minute = Local.tm_min;
    Result.Second = Local.tm_sec;
    Result.DayNumber = static_cast<int64>(std::chrono::sys_days(Date).time_since_epoch().count());
    return Result;
}

FString LSystemLibrary::GetLocalFileStamp()
{
    const FLocalTime Now = ToLocalTime(GetUnixSeconds());
    return FString::Format("{:04}-{:02}-{:02} {:02}-{:02}-{:02}", Now.Year, Now.Month, Now.Day, Now.Hour, Now.Minute, Now.Second);
}

void LSystemLibrary::Sleep(double Seconds)
{
#if defined(_WIN32)
    // The usual sleep of Windows ends up to 15 milliseconds late
    if (const HANDLE Timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS); Timer != nullptr)
    {
        // In steps of 100 nanoseconds, negative for a time from now
        LARGE_INTEGER Due;
        Due.QuadPart = -static_cast<LONGLONG>(Seconds * 1.0e7);
        const bool bSlept = SetWaitableTimer(Timer, &Due, 0, nullptr, nullptr, FALSE) != 0 && WaitForSingleObject(Timer, INFINITE) == WAIT_OBJECT_0;
        CloseHandle(Timer);
        if (bSlept)
        {
            return;
        }
    }
#endif
    std::this_thread::sleep_for(std::chrono::duration<double>(Seconds));
}

void LSystemLibrary::YieldThread()
{
    std::this_thread::yield();
}

int32 LSystemLibrary::GetLogicalCoreCount()
{
    const unsigned Count = std::thread::hardware_concurrency();
    return Count > 0 ? static_cast<int32>(Count) : 1;
}

FString LSystemLibrary::GetEnvironmentValue(FStringView Name)
{
#if defined(_WIN32)
    const wchar_t* const Value = _wgetenv(LWideTextLibrary::FromUtf8(Name).c_str());
    return Value != nullptr ? LWideTextLibrary::ToUtf8(Value) : FString();
#else
    return FString(std::getenv(FString(Name).GetCStr()));
#endif
}

bool LSystemLibrary::IsDebuggerAttached()
{
#if defined(_WIN32)
    return IsDebuggerPresent() != 0;
#else
    // Linux names the process that traces this one, 0 for none
    std::ifstream Status = std::ifstream("/proc/self/status");
    for (std::string Line; std::getline(Status, Line);)
    {
        if (Line.starts_with("TracerPid:"))
        {
            return Line.find_first_of("123456789") != std::string::npos;
        }
    }
    return false;
#endif
}
