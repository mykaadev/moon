#pragma once

#include "Containers/TArray.h"
#include "CoreTypes.h"
#include "Logging/ILogListener.h"
#include "Logging/LoggingTypes.h"
#include "Strings/FString.h"
#include "Strings/FStringView.h"
#include "Strings/TFormatString.h"
#include "Templates/Utility.h"
#include "Threading/MMutex.h"
#include "Threading/TAtomic.h"

// Writes log lines to the console
//
//     FLog::Info(LogSandbox, "Loaded {} levels.", LevelCount);
//     FLog::Warning(LogSandbox, "Health is {} of {}.", Health, MaxHealth);
//
// A line looks like "[   1.234] Sandbox: Warning: Health is 10 of 100.". Info and
// Verbose go to standard output; Warning and Error go to standard error. Safe to call
// from any thread
class FLog final
{
public: // Functions
    FLog() = delete;

    /** Writes a message that is shown only with a Verbose minimum level */
    template <typename... ArgTypes>
    static void Verbose(const FLogCategory& Category, TFormatString<ArgTypes...> Format, ArgTypes&&... Arguments)
    {
        Log(ELogLevel::Verbose, Category, Format, Forward<ArgTypes>(Arguments)...);
    }

    /** Writes an informational message */
    template <typename... ArgTypes>
    static void Info(const FLogCategory& Category, TFormatString<ArgTypes...> Format, ArgTypes&&... Arguments)
    {
        Log(ELogLevel::Info, Category, Format, Forward<ArgTypes>(Arguments)...);
    }

    /** Writes a message about something unexpected that the program recovered from */
    template <typename... ArgTypes>
    static void Warning(const FLogCategory& Category, TFormatString<ArgTypes...> Format, ArgTypes&&... Arguments)
    {
        Log(ELogLevel::Warning, Category, Format, Forward<ArgTypes>(Arguments)...);
    }

    /** Writes a message about a failure */
    template <typename... ArgTypes>
    static void Error(const FLogCategory& Category, TFormatString<ArgTypes...> Format, ArgTypes&&... Arguments)
    {
        Log(ELogLevel::Error, Category, Format, Forward<ArgTypes>(Arguments)...);
    }

    /** Writes Message as a warning when it differs from Last, the message this caller wrote before, and keeps it in Last, so a problem that stays is
     *  written once. An empty Message only clears Last */
    static void WarningOnChange(const FLogCategory& Category, FString& Last, FStringView Message);

    /** Writes an already formatted message */
    static void Write(ELogLevel Level, const FLogCategory& Category, FStringView Message);

    /** Skips messages below Level. The default is Info */
    static void SetMinimumLevel(ELogLevel Level);

    /** Sends every line written from now on to Listener too, until RemoveListener */
    static void AddListener(ILogListener& Listener);

    /** Stops sending lines to Listener */
    static void RemoveListener(ILogListener& Listener);

    /** The lowest level that is written */
    [[nodiscard]] static ELogLevel GetMinimumLevel();

private:
    /** Formats and writes a message when Level is at or above the minimum level */
    template <typename... ArgTypes>
    static void Log(ELogLevel Level, const FLogCategory& Category, TFormatString<ArgTypes...> Format, ArgTypes&&... Arguments)
    {
        if (Level < GetMinimumLevel())
        {
            return;
        }
        Write(Level, Category, FString::Format(Format, Forward<ArgTypes>(Arguments)...));
    }

    /** The text written before the message for Level */
    [[nodiscard]] static FStringView GetLevelPrefix(ELogLevel Level);

    /** Seconds since the first log line, shown at the start of each line */
    [[nodiscard]] static double GetSecondsSinceStart();

private: // Variables
    /** The lowest level that is written */
    static TAtomic<ELogLevel> MinimumLevel;

    /** Keeps lines from different threads apart, and guards the listeners */
    static MMutex OutputMutex;

    /** The registered listeners. They are not owned */
    static TArray<ILogListener*> Listeners;
};
