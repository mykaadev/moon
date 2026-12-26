#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Timeline/Types/TimelineTypes.h"

// The arithmetic of timelines: from seconds to points and back, and where a drag ends
class LTimelinesLibrary final
{
public: // Functions
    LTimelinesLibrary() = delete;

    /** How many points a second takes on rows that are Width points wide */
    [[nodiscard]] static float GetScale(const FTimelineView& View, const FTimelineState& State, float Width);

    /** Time on the nearest place that things snap to, never before 0 */
    [[nodiscard]] static float Snap(float Time, float Step);

    /** The item From after the mouse, which holds Part, went By seconds and Tracks rows on. Its edges snap unless bFree, and it stays within View */
    [[nodiscard]] static FTimelineChange Drag(const FTimelineView& View, const FTimelineChange& From, ETimelinePart Part, float By, int32 Tracks, bool bFree);

    /** Makes the timeline Factor times larger around the point At of rows that are Width points wide */
    static void Zoom(const FTimelineView& View, FTimelineState& State, float Width, float At, float Factor);

    /** Moves the view by Seconds, as far as there is something to see */
    static void Scroll(const FTimelineView& View, FTimelineState& State, float Seconds);

    /** The time between two numbers of the ruler, so that they are at least Room points apart */
    [[nodiscard]] static float GetRulerStep(float Step, float Scale, float Room);

    /** A color for the type number Index, so that things of one type look alike */
    [[nodiscard]] static FColor GetTypeColor(int32 Index);
};
