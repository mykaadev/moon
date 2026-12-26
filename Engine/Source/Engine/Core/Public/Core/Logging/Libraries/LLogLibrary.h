#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Logging/Interfaces/ILogListener.h"
#include "Core/Logging/Types/LoggingTypes.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FStringView.h"
#include "Core/Strings/Types/TFormatString.h"
#include "Core/Templates/Types/Utility.h"
#include "Core/Threading/Objects/MMutex.h"
#include "Core/Threading/Types/TAtomic.h"
#include "Core/Types/CoreTypes.h"

// Writes log lines to the console; thread-safe
class LLogLibrary final
{
public: // Functions
    LLogLibrary() = delete;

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

    /** Warns once when Message differs from Last, so a lasting problem logs once */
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

    /** How many lines were written */
    static uint64 LineCount;
};
