#pragma once

#include "Application/Insights/Types/FInsightsData.h"
#include "Core/CoreMinimal.h"

// The middle of the Insights panel: frame graph, timeline and tabs
class WInsightsFramesWidget final
{
public: // Functions
    WInsightsFramesWidget() = delete;

    /** Draws the frame graph, the timeline and the tabs in a column Width wide */
    static void Draw(FInsightsData& Data, float Width, float Height);

private:
    /** Draws the bars of the shown frames, colored by speed */
    static void DrawFrameGraph(FInsightsData& Data, float GraphHeight);

    /** Draws the frame graph's header: the name, the count and the legend */
    static void DrawFrameHeader(int32 FrameCount);

    /** Draws Frame's zones in the timeline's window, one track per thread; a click selects a zone */
    static void DrawTimeline(FInsightsData& Data, const FTraceFrame& Frame);

    /** Draws Frame's zones on Canvas; returns the zone under the mouse */
    static int32 DrawZones(const class WUICanvasWidget& Canvas, const FInsightsData& Data, const FTraceFrame& Frame, const FInsightsWindow& Window, const TArray<FInsightsLane>& Lanes, const TArray<float>& LaneTop);

    /** Draws the timeline's ruler: the frame's number, and a tick at round times across Window */
    static void DrawRuler(const class WUICanvasWidget& Canvas, const FTraceFrame& Frame, const FInsightsWindow& Window);

    /** The gap between the ruler's ticks: 1, 2 or 5 times a power of ten, about an eighth of Span */
    [[nodiscard]] static double GetTickStep(double Span);

    /** Where a time of Milliseconds into the frame lies across the timeline on Canvas */
    [[nodiscard]] static float GetTimelineX(const class WUICanvasWidget& Canvas, const FInsightsWindow& Window, double Milliseconds);

    /** How tall a lane is: its rows of zones, at least room for the thread's name */
    [[nodiscard]] static float GetLaneHeight(const FInsightsLane& Lane);

    /** Draws the timers of the selected frame or of the frames around it */
    static void DrawTimers(FInsightsData& Data);

    /** Draws each counter over the shown frames */
    static void DrawCounters(FInsightsData& Data);

    /** Draws the row of Counter: its name, value and a line over the frames */
    static void DrawCounterRow(FInsightsData& Data, const FInsightsCounter& Counter, int32 Index);

    /** Draws the log lines of the shown frames */
    static void DrawLog(FInsightsData& Data);

    /** The color a frame bar is drawn in */
    [[nodiscard]] static FColor GetSpeedColor(EFrameSpeed Speed);

private: // Variables
    /** The height of one row of zones in the timeline */
    static constexpr float RowHeight = 19.0f;

    /** The height of the timeline's ruler */
    static constexpr float RulerHeight = 22.0f;

    /** The height of one zone's bar in the timeline */
    static constexpr float ZoneBarHeight = 17.0f;

    /** The width of the timeline's column of thread names */
    static constexpr float LabelColumnWidth = 110.0f;
};
