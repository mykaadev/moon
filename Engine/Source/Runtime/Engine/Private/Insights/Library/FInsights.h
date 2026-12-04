#pragma once

#include "CoreMinimal.h"
#include "Insights/Data/FInsightsData.h"

#if !ENGINE_BUILD_SHIPPING

// Insights' work: what it shows, the selection, the timeline's window, and the numbers the panel draws
class FInsights final
{
public: // Functions
    FInsights() = delete;

    /** Names this program for the live link, and shows the trace that -Trace names */
    static TResult<void> Start(FInsightsData& Data, class MApplication& Application);

    /** Waits for the live link's writing and removes this program's live file */
    static void Stop(FInsightsData& Data, class MApplication& Application);

    /** Refreshes the shown frames, runs the live link, and opens a trace chosen in the dialog; returns an error to show, once */
    [[nodiscard]] static TOptional<FString> Update(FInsightsData& Data, class MApplication& Application);

    /** Notes that the panel was drawn this frame */
    static void MarkPanelDrawn(FInsightsData& Data);

    /** This program's trace, other programs' live files, and the saved traces */
    [[nodiscard]] static TArray<FInsightsSession> GetSessions(const FInsightsData& Data, const class MApplication& Application);

    /** Shows Session */
    static TResult<void> ShowSession(FInsightsData& Data, const FInsightsSession& Session);

    /** Shows an .mtrace file: a path, or a name in the traces folder */
    static TResult<void> OpenTrace(FInsightsData& Data, FStringView Path);

    /** Shows this program's trace, following new frames */
    static void ShowLiveTrace(FInsightsData& Data);

    /** Opens the Open Trace dialog in the traces folder */
    static void OpenTraceDialog(FInsightsData& Data, class MApplication& Application);

    /** Starts or stops following new frames; for a saved file, shows this program's trace again */
    static void ToggleFollowing(FInsightsData& Data);

    /** The shown trace's name */
    [[nodiscard]] static FString GetShownName(const FInsightsData& Data, const class MApplication& Application);

    /** True when the shown trace gets new frames: this program's, or a live file */
    [[nodiscard]] static bool CanFollow(const FInsightsData& Data);

    /** The channels, and whether each records */
    [[nodiscard]] static TArray<FInsightsChannel> GetChannels();

    /** The folder that traces are saved in: Traces in the user's data folder */
    [[nodiscard]] static TResult<FString> GetTracesDirectory();

    /** Saves the shown frames in the traces folder, and returns the file's path */
    static TResult<FString> SaveTrace(const FInsightsData& Data);

    /** Writes the shown frames as a Chrome trace in the traces folder, and returns the file's path */
    static TResult<FString> ExportTrace(const FInsightsData& Data);

    /** The shown frames, oldest first */
    [[nodiscard]] static TArrayView<const FTraceFrame> GetFrames(const FInsightsData& Data);

    /** The selected frame, or the newest; null when there are no frames */
    [[nodiscard]] static const FTraceFrame* GetSelectedFrame(const FInsightsData& Data);

    /** The selected frame's place in the shown frames, or the newest's; IndexNone when there are no frames */
    [[nodiscard]] static int32 GetSelectedPlace(const FInsightsData& Data);

    /** Selects the frame with Index and stops following */
    static void SelectFrame(FInsightsData& Data, uint64 Index);

    /** Selects the next frame slower than the 60 fps budget, from the first again after the last */
    static void SelectNextHitch(FInsightsData& Data);

    /** Selects the zone at Zone in the selected frame, or none for IndexNone, and stops following */
    static void SelectZone(FInsightsData& Data, int32 Zone);

    /** Makes Name's zones stand out, or none when it already does */
    static void HighlightTimer(FInsightsData& Data, FStringView Name);

    /** Adds the timers of one frame, or of the 40 frames around it */
    static void SetTimersOverFrames(FInsightsData& Data, bool bOverFrames);

    /** Zooms the timeline by Factor, keeping Around (milliseconds into the frame) in place; the selected zone's middle when unset */
    static void Zoom(FInsightsData& Data, double Factor, TOptional<double> Around = {});

    /** Shows the whole frame in the timeline */
    static void FitFrame(FInsightsData& Data);

    /** Moves the timeline's window by a third of its width, earlier for a negative Direction */
    static void Pan(FInsightsData& Data, int32 Direction);

    /** The milliseconds the timeline spans for Frame: the frame, and the GPU's work for it, which ends after it */
    [[nodiscard]] static double GetSpanMilliseconds(const FTraceFrame& Frame);

    /** The part of Frame the timeline shows */
    [[nodiscard]] static FInsightsWindow GetWindow(const FInsightsData& Data, const FTraceFrame& Frame);

    /** The timers of the selected frame, or of the 40 frames around it */
    [[nodiscard]] static TArray<FTraceTimer> GetTimers(const FInsightsData& Data);

    /** Each counter over the shown frames, in the order they first appear */
    [[nodiscard]] static TArray<FInsightsCounter> GetCounters(const FInsightsData& Data);

    /** The log lines of the shown frames, oldest first */
    [[nodiscard]] static TArray<FInsightsLogLine> GetLogLines(const FInsightsData& Data);

    /** What the Details column shows */
    [[nodiscard]] static FInsightsDetails GetDetails(const FInsightsData& Data);

    /** The timeline's tracks for Frame: the main thread, the workers in order, then the GPU */
    [[nodiscard]] static TArray<FInsightsLane> GetLanes(const FTraceFrame& Frame);

    /** A thread's name, such as "Main thread" */
    [[nodiscard]] static FString GetThreadName(int32 Thread);

    /** What a thread runs, such as "worker" */
    [[nodiscard]] static FStringView GetThreadRole(int32 Thread);

    /** How fast a frame of Milliseconds is */
    [[nodiscard]] static EFrameSpeed GetFrameSpeed(double Milliseconds);

    /** A time such as "320 µs" or "4.25 ms" */
    [[nodiscard]] static FString FormatMilliseconds(double Milliseconds);

    /** A zone's color, the same for the same name */
    [[nodiscard]] static FColor GetZoneColor(FStringView Name);

    /** The time the frame graph's bars reach the top at */
    static constexpr double GraphTopMilliseconds = 30.0;

    /** The frame budgets of 60 and 120 frames per second */
    static constexpr double Budget60Milliseconds = 16.7;
    static constexpr double Budget120Milliseconds = 8.3;

    /** A zone longer than this is shown as a warning */
    static constexpr double LongZoneMilliseconds = 4.0;

    /** The most the timeline zooms in */
    static constexpr double MaxZoom = 64.0;

    /** How many frames the timers add up over */
    static constexpr int32 TimerFrames = 40;

private:
    /** Shows Recording from Path, with nothing selected */
    static void Show(FInsightsData& Data, MTraceRecording Recording, FStringView Path, bool bLive);

    /** Reads this program's frames, or the shown live file when it changed, while following */
    static void RefreshShown(FInsightsData& Data, class MApplication& Application);

    /** The middle of the selected zone, or of the window, in milliseconds into the frame */
    [[nodiscard]] static double GetFocus(const FInsightsData& Data, const FTraceFrame& Frame);

    /** The facts, budget and hint of Frame */
    static void AddFrameDetails(FInsightsDetails& Details, TArrayView<const FTraceFrame> Frames, int32 Place);

    /** The facts, children and hint of the zone at Zone in Frame */
    static void AddZoneDetails(FInsightsDetails& Details, const FTraceFrame& Frame, int32 Zone);

    /** True when Inner lies inside Outer on the same thread, one level deeper or more */
    [[nodiscard]] static bool Contains(const FTraceZone& Outer, const FTraceZone& Inner);
};

#endif
