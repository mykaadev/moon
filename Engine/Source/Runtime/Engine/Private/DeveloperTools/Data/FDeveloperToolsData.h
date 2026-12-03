#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "Logging/Library/FLog.h"

#if !ENGINE_BUILD_SHIPPING

// One row of the Stats panel
struct FStatRow final
{
    /** What it is, such as "Frame rate" */
    FString Label;

    /** Its value, as text */
    FString Value;

    /** True for numbers that read better in the monospace font */
    bool bMono = false;
};

// The Output Log panel's lines, through its filters
struct FLogView final
{
    /** The lines that pass the filters, oldest first */
    TArray<FLogLine> Shown;

    /** How many lines are kept in all */
    int32 Total = 0;
};

// The developer overlay's state: its toggle key and the Output Log's filters. Only the
// FDeveloperTools library writes it
struct FDeveloperToolsData final
{
    /** The key that shows and hides the overlay, when it has one */
    TOptional<EKey> ToggleKey;

    /** True between Start and Stop */
    bool bStarted = false;

    /** The Output Log's text filter, and its level filter (0 all, 1 warnings and errors, 2 errors) */
    FString LogFilter;
    int32 LogLevelFilter = 0;
};

#endif
