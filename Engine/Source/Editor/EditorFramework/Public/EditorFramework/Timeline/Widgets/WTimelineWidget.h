#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Timeline/Types/TimelineTypes.h"

// Rows of moments and ranges below a ruler, which a person moves with the mouse. Ctrl and the wheel make it larger, the middle button moves
// it, and Alt puts things between the places that they snap to
class WTimelineWidget final
{
public: // Functions
    WTimelineWidget() = delete;

    /** Draws View with the widget id Id, Size points large; what a person did. View stays as it is, so the one who shows it makes the changes */
    [[nodiscard]] static FTimelineEvents Draw(FStringView Id, FVector2 Size, const FTimelineView& View, FTimelineState& State);

private: // Types
    /** Where the parts of the timeline are, in points */
    struct FLayout final
    {
        /** Where the rows start, after their names */
        float Left = 0.0f;

        /** How wide the rows are */
        float Width = 0.0f;

        /** The height of the ruler */
        float Ruler = 0.0f;

        /** The height of a row */
        float Row = 0.0f;

        /** How many points a second takes */
        float Scale = 1.0f;
    };

private: // Functions
    /** Draws View over the whole region that is open */
    static void DrawCanvas(const FTimelineView& View, FTimelineState& State, FTimelineEvents& Events);

    /** Draws the ruler, the rows with their names and the lines of the ruler through them */
    static void DrawRows(const class WUICanvasWidget& Canvas, const FTimelineView& View, const FTimelineState& State, const FLayout& Layout);

    /** Draws Item, brighter while the mouse is over it */
    static void DrawItem(const WUICanvasWidget& Canvas, const FTimelineItem& Item, const FTimelineState& State, const FLayout& Layout, bool bHovered);

    /** The item under Mouse, the last drawn first, and the part of it; null for none */
    [[nodiscard]] static const FTimelineItem* FindItem(FVector2 Mouse, const FTimelineView& View, const FTimelineState& State, const FLayout& Layout, ETimelinePart& OutPart);

    /** Handles the button that holds the timeline, and reports what it does in Events */
    static void Hold(const WUICanvasWidget& Canvas, const FTimelineView& View, FTimelineState& State, const FLayout& Layout, const FTimelineSpot& Spot, ETimelinePart Part,
        FTimelineEvents& Events);
};
