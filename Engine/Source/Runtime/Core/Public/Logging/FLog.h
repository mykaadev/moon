#pragma once

#include "Containers/TArray.h"
#include "CoreTypes.h"
#include "Strings/TFormatString.h"
#include "Strings/FString.h"
#include "Strings/FStringView.h"
#include "Templates/Utility.h"
#include "Threading/TAtomic.h"
#include "Threading/MMutex.h"

// How important a log message is
enum class ELogLevel : uint8
{
    Verbose,
    Info,
    Warning,
    Error,
};

// A named log channel. Declare one for each area of code, at the top of a .cpp file
//
//     static constexpr FLogCategory LogSandbox{"Sandbox"};
//
// or in a header when many files share it
//
//     inline constexpr FLogCategory LogRendering{"Rendering"};
struct FLogCategory final
{
    /** Shown at the start of each message of this category */
    FStringView Name;
};

/** Category for messages from Core */
inline constexpr FLogCategory LogCore{"Core"};

// One written log message, as listeners receive it
struct FLogLine final
{
    /** Seconds since the first log line */
    double Seconds = 0.0;

    /** How important the message is */
    ELogLevel Level = ELogLevel::Info;

    /** The name of the category */
    FString Category;

    /** The message, without the time, category and level */
    FString Message;
};

// Receives every log line that is written, for example to show the log in a panel.
// Register with FLog::AddListener and remove it before it is destroyed
class ILogListener
{
public: // Functions
    /** Destructor */
    virtual ~ILogListener() = default;

    /** Called for each written line, on the thread that logs it. Keep it short: the log waits for it */
    virtual void OnLogLine(const FLogLine& Line) = 0;
};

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
