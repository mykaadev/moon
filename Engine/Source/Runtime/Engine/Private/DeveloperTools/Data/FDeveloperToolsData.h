#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "Logging/Library/FLog.h"
#include "Profiling/Library/FTrace.h"
#include "Profiling/MTraceRecording.h"

#if !ENGINE_BUILD_SHIPPING

// How fast a frame was, against the frame budgets
enum class EFrameSpeed : uint8
{
    Fast,       // Within the 120 fps budget
    OverBudget, // Over the 120 fps budget
    Hitch,      // Over the 60 fps budget
};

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

// What the Insights panel shows: the newest frames' times, and the selected frame
struct FInsightsView final
{
    /** The frames' times in milliseconds, and their numbers, oldest first */
    TArray<float> Milliseconds;
    TArray<uint64> Indices;

    /** The selected frame; its Index is 0 when there are no frames */
    FTraceFrame Selected;

    /** True while the trace keeps new frames */
    bool bRecording = true;

    /** The opened trace file's name; empty while the panel shows the live trace */
    FString OpenedName;

};

// The developer overlay's state: its toggle key, the Output Log's filters, and what Insights
// has selected. Only the FDeveloperTools library writes it
struct FDeveloperToolsData final
{
    /** The key that shows and hides the overlay, when it has one */
    TOptional<EKey> ToggleKey;

    /** True between Start and Stop */
    bool bStarted = false;

    /** The Output Log's text filter, and its level filter (0 all, 1 warnings and errors, 2 errors) */
    FString LogFilter;
    int32 LogLevelFilter = 0;

    /** The frame Insights shows; 0 for the newest */
    uint64 SelectedFrameIndex = 0;

    /** The zone that Insights highlights; empty for none */
    FString SelectedZoneName;

    /** The trace file Insights shows instead of the live trace; null for the live trace */
    TSharedPtr<class MTraceRecording> Opened;

    /** The opened file's path */
    FString OpenedPath;
};

#endif
