#pragma once

#include "CoreMinimal.h"
#include "Insights/Data/FInsightsData.h"
#include "UI/Data/FUIStyle.h"

#if !ENGINE_BUILD_SHIPPING

// What Insights shows about the shown frames: timers, counters, log lines, details and tracks,
// and how times are written and colored
class FInsightsStats final
{
public: // Functions
    FInsightsStats() = delete;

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

    /** A zone's color from the theme Style, the same for the same name */
    [[nodiscard]] static FColor GetZoneColor(const FUIStyle& Style, FStringView Name);

public: // Variables
    /** The time the frame graph's bars reach the top at */
    static constexpr double GraphTopMilliseconds = 30.0;

    /** The frame budget of 60 frames per second */
    static constexpr double Budget60Milliseconds = 16.7;

    /** The frame budget of 120 frames per second */
    static constexpr double Budget120Milliseconds = 8.3;

    /** A zone longer than this is shown as a warning */
    static constexpr double LongZoneMilliseconds = 4.0;

    /** How many frames the timers add up over */
    static constexpr int32 TimerFrames = 40;

private:
    /** The facts, budget and hint of Frame */
    static void AddFrameDetails(FInsightsDetails& Details, const FTraceFrame& Frame);

    /** Adds the main thread's top-level zones of Frame to the budget, by name in the order they ran; returns their total milliseconds */
    static double AddBudget(FInsightsDetails& Details, const FTraceFrame& Frame);

    /** The facts, children and hint of the zone at Zone in Frame */
    static void AddZoneDetails(FInsightsDetails& Details, const FTraceFrame& Frame, int32 Zone);

    /** True when Inner lies inside Outer on the same thread, one level deeper or more */
    [[nodiscard]] static bool Contains(const FTraceZone& Outer, const FTraceZone& Inner);
};

#endif
