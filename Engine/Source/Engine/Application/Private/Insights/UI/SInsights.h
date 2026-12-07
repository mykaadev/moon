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

    /** The console commands' names, in the order they are added: save, open, export, live */
    static constexpr FStringView CommandNames[] = {"trace.save", "trace.open", "trace.export", "trace.live"};

private:
    /** Adds the trace.* console commands */
    void RegisterCommands();

    /** Draws the panel */
    void DrawPanel();

    /** Draws the toolbar: the shown trace, recording and files, then the window buttons */
    void DrawToolbar();

    /** Draws the timeline's zoom and pan buttons, its window, and the next hitch button */
    void DrawWindowButtons();

    /** Draws the sessions and the trace channels in a column Width wide */
    void DrawSessions(float Width, float Height);

    /** Draws the selection's details in a column Width wide */
    void DrawDetails(float Width, float Height);

    /** Draws the selected zone's child zones, each of which a click selects */
    void DrawChildren(TArrayView<const int32> Children);

    /** Draws the frame budget bar and its legend */
    void DrawBudget(const FInsightsDetails& Details);

private: // Variables
    /** The application */
    class MApplication& Application;

    /** The panel's state, which only the FInsights libraries write */
    FInsightsData Data;
};

#endif
