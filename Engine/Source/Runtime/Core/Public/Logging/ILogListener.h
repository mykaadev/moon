#pragma once

#include "CoreMinimal.h"
#include "Logging/LoggingTypes.h"

// Receives every log line that is written, for example to show the log in a panel.
// Register with FLog::AddListener and remove it before it is destroyed. Lines arrive while the
// log is locked, from any thread that writes one: a listener must not write to the log or add
// or remove listeners, or the thread waits on itself forever
class ILogListener
{
public: // Functions
    /** Destructor */
    virtual ~ILogListener() = default;

    /** Called for each written line, on the thread that logs it. Keep it short: the log waits for it */
    virtual void OnLogLine(const FLogLine& Line) = 0;
};
