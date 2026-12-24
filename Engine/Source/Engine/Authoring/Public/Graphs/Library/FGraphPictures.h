#pragma once

#include "CoreMinimal.h"
#include "Graphs/Data/FGraphPicture.h"

// Places the boxes of a graph picture, and finds what is where in it. All sizes are in points at the zoom 1
class FGraphPictures final
{
public: // Functions
    FGraphPictures() = delete;

    /** The size of each box */
    static constexpr FVector2 NodeSize = FVector2(176.0f, 36.0f);

    /** Places the boxes by their columns and rows in Room points around 0, 0, wider than Room when it is too small.
     * A column that fits in Room stands in its middle, and a longer one starts at its top */
    static void PlaceColumns(FGraphPicture& Picture, FVector2 Room);

    /** The corners of the box around all boxes; both 0, 0 without one */
    static void GetBounds(const FGraphPicture& Picture, FVector2& OutMin, FVector2& OutMax);

    /** The box at Point, or IndexNone */
    [[nodiscard]] static int32 FindAt(const FGraphPicture& Picture, FVector2 Point);

    /** The box with the id Id, or IndexNone */
    [[nodiscard]] static int32 FindNode(const FGraphPicture& Picture, FStringView Id);

    /** True when each word of Search is in a text of Node */
    [[nodiscard]] static bool Matches(const FGraphNodeView& Node, FStringView Search);

    /** The next box after the index After that Search matches, from the start again after the last one, or IndexNone */
    [[nodiscard]] static int32 FindText(const FGraphPicture& Picture, FStringView Search, int32 After);

    /** The points of the line from From to To. It leaves to the right and arrives from the left, and a line that goes back
     * swings out by at most Swing on both sides */
    [[nodiscard]] static TArray<FVector2> MakeLine(FVector2 From, FVector2 To, float Swing);

    /** The next larger zoom step than Zoom, or the next smaller one */
    [[nodiscard]] static float StepZoom(float Zoom, bool bLarger);

    /** The largest zoom step up to 1 that shows Size points in Room points */
    [[nodiscard]] static float FitZoom(FVector2 Size, FVector2 Room);
};
