#pragma once

#include "Application/Insights/Types/FInsightsData.h"
#include "Core/CoreMinimal.h"

// The Insights panel: the profiler of Debug and Development builds
class WInsightsWidget final
{
public: // Functions
    WInsightsWidget() = delete;

    /** Draws the panel, with the sessions as they are at Now; its file dialog opens over Window */
    static void Draw(FInsightsData& Data, class MWindow& Window, double Now);

private:
    /** Draws the toolbar: the shown trace, recording and files, then the window buttons */
    static void DrawToolbar(FInsightsData& Data, class MWindow& Window);

    /** Draws the timeline's zoom and pan buttons, its window, and the next hitch button */
    static void DrawWindowButtons(FInsightsData& Data);

    /** Draws the sessions and the trace channels in a column Width wide */
    static void DrawSessions(FInsightsData& Data, double Now, float Width, float Height);

    /** Draws the selection's details in a column Width wide */
    static void DrawDetails(FInsightsData& Data, float Width, float Height);

    /** Draws the selected zone's child zones, each of which a click selects */
    static void DrawChildren(FInsightsData& Data, TArrayView<const int32> Children);

    /** Draws the frame budget bar and its legend */
    static void DrawBudget(const FInsightsDetails& Details);
};
