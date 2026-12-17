#pragma once

#include "Containers/TArray.h"
#include "CoreTypes.h"
#include "Strings/FString.h"
#include "Strings/FStringView.h"
#include "Strings/TFormatString.h"
#include "Templates/Utility.h"
#include "Threading/MMutex.h"
#include "Threading/TAtomic.h"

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
//     static constexpr FLogCategory LogSandbox = FLogCategory("Sandbox");
//
// or in a header when many files share it
//
//     inline constexpr FLogCategory LogRendering = FLogCategory("Rendering");
struct FLogCategory final
{
    /** Shown at the start of each message of this category */
    FStringView Name;
};

/** Category for messages from Core */
inline constexpr FLogCategory LogCore = FLogCategory("Core");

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
