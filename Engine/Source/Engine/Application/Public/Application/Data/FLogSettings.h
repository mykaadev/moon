#pragma once

#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"

// What the log writes, such as log.Level. The application applies them as it starts and after
// each change
struct FLogSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "log";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Logging";

    /** The full name of Level's setting, for the command line */
    static constexpr FStringView LevelName = "log.Level";

    /** The least important log messages that are written */
    MPROPERTY(Setting, Tooltip("The least important log messages that are written"))
    ELogLevel Level = ELogLevel::Info;
};
