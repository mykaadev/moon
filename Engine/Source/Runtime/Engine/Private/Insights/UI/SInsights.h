#pragma once

#include "CoreMinimal.h"
#include "Insights/Data/FInsightsData.h"

#if !ENGINE_BUILD_SHIPPING

// The Insights panel: the profiler of Debug and Development builds, with the sessions and channels,
// the frame graph, the timeline, the timers, counters and log, and the selection's details
class SInsights final
{
public: // Functions
    /** Constructor */
    explicit SInsights(class MApplication& InApplication);

    /** Checks that Stop was called */
    ~SInsights();

    SInsights(const SInsights&) = delete;
    SInsights& operator=(const SInsights&) = delete;

    /** Adds the panel and the trace commands */
    void Start();

    /** Removes them */
    void Stop();

    /** Refreshes the frames and runs the live link. Called once per frame */
    void Update();

    /** The panel's id */
    static constexpr FStringView PanelId = "Debug.Insights";

private:
    /** Adds the trace.* console commands */
    void RegisterCommands();

    /** Draws the panel */
    void DrawPanel();

    /** Draws the toolbar: recording, files, the timeline's zoom and the next hitch */
    void DrawToolbar();

    /** Draws the sessions and the trace channels in a column Width wide */
    void DrawSessions(float Width, float Height);

    /** Draws the frame graph, the timeline and the tabs in a column Width wide */
    void DrawCenter(float Width, float Height);

    /** Draws the bars of the shown frames, GraphHeight tall and colored by speed; a click selects a frame */
    void DrawFrameGraph(float GraphHeight);

    /** Draws Frame's zones in the timeline's window, one track per thread; a click selects a zone */
    void DrawTimeline(const FTraceFrame& Frame);

    /** Draws the timers of the selected frame or of the frames around it */
    void DrawTimers();

    /** Draws each counter over the shown frames */
    void DrawCounters();

    /** Draws the log lines of the shown frames */
    void DrawLog();

    /** Draws the selection's details in a column Width wide */
    void DrawDetails(float Width, float Height);

    /** Draws the frame budget bar and its legend */
    void DrawBudget(const FInsightsDetails& Details);

    /** The color a frame bar is drawn in */
    [[nodiscard]] static FColor GetSpeedColor(EFrameSpeed Speed);

private: // Variables
    /** The application */
    class MApplication& Application;

    /** The panel's state, which only the FInsights libraries write */
    FInsightsData Data;
};

#endif
