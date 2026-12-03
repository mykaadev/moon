#include "Logging/Library/FLog.h"
#include "Profiling/Library/FTrace.h"

#include <chrono>
#include <cstdio>
#include <print>

TAtomic<ELogLevel> FLog::MinimumLevel = ELogLevel::Info;
MMutex FLog::OutputMutex;
TArray<ILogListener*> FLog::Listeners;

void FLog::Write(ELogLevel Level, const FLogCategory& Category, FStringView Message)
{
    const double Seconds = GetSecondsSinceStart();
#if !ENGINE_BUILD_SHIPPING
    FTrace::Message(Level, Category.Name, Message);
#endif
    std::FILE* const Stream = Level >= ELogLevel::Warning ? stderr : stdout;

    const MScopeLock Lock(OutputMutex);
    std::println(Stream, "[{:8.3f}] {}: {}{}", Seconds, Category.Name, GetLevelPrefix(Level), Message);
    std::fflush(Stream);

    if (!Listeners.IsEmpty())
    {
        FLogLine Line;
        Line.Seconds = Seconds;
        Line.Level = Level;
        Line.Category = FString(Category.Name);
        Line.Message = FString(Message);
        for (ILogListener* const Listener : Listeners)
        {
            Listener->OnLogLine(Line);
        }
    }
}

void FLog::AddListener(ILogListener& Listener)
{
    const MScopeLock Lock(OutputMutex);
    Listeners.AddUnique(&Listener);
}

void FLog::RemoveListener(ILogListener& Listener)
{
    const MScopeLock Lock(OutputMutex);
    Listeners.Remove(&Listener);
}

void FLog::SetMinimumLevel(ELogLevel Level)
{
    MinimumLevel = Level;
}

ELogLevel FLog::GetMinimumLevel()
{
    return MinimumLevel;
}

FStringView FLog::GetLevelPrefix(ELogLevel Level)
{
    switch (Level)
    {
    case ELogLevel::Verbose: return "Verbose: ";
    case ELogLevel::Info:    return "";
    case ELogLevel::Warning: return "Warning: ";
    case ELogLevel::Error:   return "Error: ";
    }
    return "";
}

double FLog::GetSecondsSinceStart()
{
    // Initialized on the first call, which is the first log line
    static const std::chrono::steady_clock::time_point StartTime = std::chrono::steady_clock::now();
    const std::chrono::duration<double> Elapsed = std::chrono::steady_clock::now() - StartTime;
    return Elapsed.count();
}
