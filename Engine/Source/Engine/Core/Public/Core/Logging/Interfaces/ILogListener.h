#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Logging/Types/LoggingTypes.h"

// Receives every log line; remove it before destroying it
class ILogListener
{
public: // Functions
    /** Destructor */
    virtual ~ILogListener() = default;

    /** Called for each written line, on the thread that logs it. Keep it short: the log waits for it */
    virtual void OnLogLine(const FLogLine& Line) = 0;
};
