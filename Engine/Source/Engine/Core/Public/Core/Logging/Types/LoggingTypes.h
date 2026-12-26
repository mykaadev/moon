#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FStringView.h"
#include "Core/Strings/Types/TFormatString.h"
#include "Core/Templates/Types/Utility.h"
#include "Core/Threading/Objects/MMutex.h"
#include "Core/Threading/Types/TAtomic.h"
#include "Core/Types/CoreTypes.h"

// How important a log message is
enum class ELogLevel : uint8
{
    Verbose,
    Info,
    Warning,
    Error,
};

// A named log channel, declared per code area at the top of a .cpp or in a shared header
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
    /** Its place among all lines since the program started, from 1 */
    uint64 Number = 0;

    /** Seconds since the first log line */
    double Seconds = 0.0;

    /** How important the message is */
    ELogLevel Level = ELogLevel::Info;

    /** The name of the category */
    FString Category;

    /** The message, without the time, category and level */
    FString Message;
};
