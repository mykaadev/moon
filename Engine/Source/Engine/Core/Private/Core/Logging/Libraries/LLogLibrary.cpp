#include "Core/Logging/Libraries/LLogLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Misc/Libraries/LTerminalLibrary.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"

TAtomic<ELogLevel> LLogLibrary::MinimumLevel = ELogLevel::Info;
MMutex LLogLibrary::OutputMutex;
TArray<ILogListener*> LLogLibrary::Listeners;
uint64 LLogLibrary::LineCount = 0;

void LLogLibrary::WarningOnChange(const FLogCategory& Category, FString& Last, FStringView Message)
{
    if (FStringView(Last) == Message)
    {
        return;
    }
    if (!Message.IsEmpty() && ELogLevel::Warning >= GetMinimumLevel())
    {
        Write(ELogLevel::Warning, Category, Message);
    }
    Last = FString(Message);
}

void LLogLibrary::Write(ELogLevel Level, const FLogCategory& Category, FStringView Message)
{
    const double Seconds = GetSecondsSinceStart();
#if !ENGINE_BUILD_SHIPPING
    LTraceLibrary::Message(Level, Category.Name, Message);
#endif
    const MScopeLock Lock(OutputMutex);
    ++LineCount;
    LTerminalLibrary::WriteLine(FString::Format("[{:8.3f}] {}: {}{}", Seconds, Category.Name, GetLevelPrefix(Level), Message), Level >= ELogLevel::Warning);

    if (!Listeners.IsEmpty())
    {
        FLogLine Line;
        Line.Number = LineCount;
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

void LLogLibrary::AddListener(ILogListener& Listener)
{
    const MScopeLock Lock(OutputMutex);
    Listeners.AddUnique(&Listener);
}

void LLogLibrary::RemoveListener(ILogListener& Listener)
{
    const MScopeLock Lock(OutputMutex);
    Listeners.Remove(&Listener);
}

void LLogLibrary::SetMinimumLevel(ELogLevel Level)
{
    MinimumLevel = Level;
}

ELogLevel LLogLibrary::GetMinimumLevel()
{
    return MinimumLevel;
}

FStringView LLogLibrary::GetLevelPrefix(ELogLevel Level)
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

double LLogLibrary::GetSecondsSinceStart()
{
    // Initialized on the first call, which is the first log line
    static const uint64 StartTime = LSystemLibrary::GetMonotonicNanoseconds();
    return static_cast<double>(LSystemLibrary::GetMonotonicNanoseconds() - StartTime) / 1.0e9;
}
