#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Jobs/Types/JobsTypes.h"
#include "Core/Profiling/Objects/MTraceRecording.h"
#include "Platform/Objects/MFileDialog.h"

// How fast a frame was, against the frame budgets
enum class EFrameSpeed : uint8
{
    Fast,       // Within the 120 fps budget
    OverBudget, // Over the 120 fps budget
    Hitch,      // Over the 60 fps budget
};

// What a session in the Sessions list is
enum class EInsightsSessionType : uint8
{
    ThisProgram, // the trace of the program Insights runs in
    Live,        // a running program's live file
    Ended,       // a live file that stopped changing
    Saved,       // a saved .mtrace file
};

// A trace in the Sessions list
struct FInsightsSession final
{
    /** The shown name */
    FString Name;

    /** The line under the name */
    FString Detail;

    /** The file; empty for this program's trace */
    FString Path;

    /** What it is */
    EInsightsSessionType Type = EInsightsSessionType::Saved;

    /** True when Insights shows it */
    bool bShown = false;
};

// A row of the Trace channels list
struct FInsightsChannel final
{
    /** The shown name */
    FStringView Name;

    /** How much it costs while on */
    FStringView Cost;

    /** The channel; unset for frames, which are always recorded */
    TOptional<ETraceChannel> Channel;

    /** True while it records */
    bool bOn = true;
};

// A track of the timeline: one thread's zones
struct FInsightsLane final
{
    /** The main thread's track */
    FInsightsLane() = default;

    /** The track of the thread InThread, with one row */
    explicit FInsightsLane(int32 InThread)
        : Thread(InThread)
    {
    }

    /** The thread whose zones it shows */
    int32 Thread = 0;

    /** Its rows: one per zone depth */
    int32 Rows = 1;
};

// A line of facts in the Details column
struct FInsightsFact final
{
    /** A fact without a label yet */
    FInsightsFact() = default;

    /** What the fact is and its value, which bInWarning marks as a warning */
    FInsightsFact(FStringView InLabel, FString InValue, bool bInWarning = false)
        : Label(InLabel)
        , Value(MoveTemp(InValue))
        , bWarning(bInWarning)
    {
    }

    /** What it is */
    FString Label;

    /** Its value */
    FString Value;

    /** True for a value that is a warning */
    bool bWarning = false;
};

// A part of the frame budget bar
struct FInsightsBudgetPart final
{
    /** A part without a name yet */
    FInsightsBudgetPart() = default;

    /** The part of the zones named InName, which took InMilliseconds */
    FInsightsBudgetPart(FStringView InName, double InMilliseconds)
        : Name(InName)
        , Milliseconds(InMilliseconds)
    {
    }

    /** The zone's name */
    FString Name;

    /** Its time */
    double Milliseconds = 0.0;
};

// What the Details column shows: the selected zone, or the frame when none is selected
struct FInsightsDetails final
{
    /** The column's title */
    FString Title;

    /** The facts */
    TArray<FInsightsFact> Facts;

    /** The frame's top-level main-thread zones, for the budget bar; empty for a zone */
    TArray<FInsightsBudgetPart> Budget;

    /** The zone's direct children, as indices into the frame's zones */
    TArray<int32> Children;

    /** Advice about the selection; empty for none */
    FString Hint;
};

// A counter over the shown frames
struct FInsightsCounter final
{
    /** The counter's name */
    FString Name;

    /** Its value in each shown frame; unset where the frame did not record it */
    TArray<TOptional<double>> Values;

    /** The highest value */
    double Max = 0.0;
};

// A log line with the frame it was written in
struct FInsightsLogLine final
{
    /** No line yet */
    FInsightsLogLine() = default;

    /** The line InMessage of the frame with the number InFrame */
    FInsightsLogLine(uint64 InFrame, const FTraceMessage* InMessage)
        : Frame(InFrame)
        , Message(InMessage)
    {
    }

    /** The frame's number */
    uint64 Frame = 0;

    /** The line */
    const FTraceMessage* Message = nullptr;
};

// The part of a frame the timeline shows, in milliseconds into the frame
struct FInsightsWindow final
{
    /** The first millisecond */
    FInsightsWindow() = default;

    /** The part from InStart to InEnd */
    FInsightsWindow(double InStart, double InEnd)
        : Start(InStart)
        , End(InEnd)
    {
    }

    /** Where it starts */
    double Start = 0.0;

    /** Where it ends */
    double End = 1.0;
};

// A file that the live link watches, and when it last changed
struct FInsightsWatch final
{
    /** The file's change stamp when last checked */
    TOptional<uint64> Stamp;

    /** When the stamp last changed, in run seconds */
    double ChangedSeconds = -1.0;
};

// Insights' state: what it shows, what is selected, and the live link between programs
struct FInsightsData final
{
    /** This program's name, as in its window title */
    FString Program;

    /** The frames shown */
    TSharedPtr<MTraceRecording> Shown;

    /** The shown file; empty for this program's trace */
    FString ShownPath;

    /** True when the shown file is another program's live file */
    bool bShownLive = false;

    /** True while new frames replace the shown ones */
    bool bFollowing = true;

    /** The shown live file's change stamp when it was read */
    TOptional<uint64> ShownStamp;

    /** When the shown frames and the saved traces are next refreshed, in run seconds */
    double NextRefreshSeconds = 0.0;

    /** The trace files in the traces folder, the last by name first */
    TArray<FString> SavedTraces;

    /** The selected frame's number; 0 for the newest */
    uint64 SelectedFrameIndex = 0;

    /** The selected zone, as an index into the selected frame's zones */
    int32 SelectedZone = IndexNone;

    /** The timer whose zones stand out; empty for none */
    FString HighlightedTimer;

    /** How many times the timeline is zoomed in */
    double Zoom = 1.0;

    /** The middle of the timeline's window, in milliseconds into the frame */
    double WindowCenter = 0.0;

    /** True when the timers add up the 40 frames around the selected one */
    bool bTimersOverFrames = false;

    /** The Open Trace dialog */
    MFileDialog OpenDialog;

    /** True when the panel was drawn in the last frame */
    bool bPanelDrawn = false;

    /** This program's name in other programs' Sessions lists, and its live file's base name */
    FString LinkName;

    /** The folder of the live files, or empty when there is none */
    FString LiveDirectory;

    /** When the live link next runs, in run seconds */
    double NextLinkSeconds = 0.0;

    /** How many times this program wrote the listening file */
    uint64 ListeningBeats = 0;

    /** What another program last wrote in the listening file */
    FString Heard;

    /** When that last changed, in run seconds; unset before a change was seen */
    TOptional<double> HeardSeconds;

    /** The channels that this program last wrote in the listening file or took from it */
    TOptional<uint32> SharedChannels;

    /** True while this program writes its live file */
    bool bPublishing = false;

    /** The job that writes the live file */
    FJobHandle PublishJob;

    /** Other programs' live files, by path */
    TMap<FString, FInsightsWatch> LiveFiles;
};
