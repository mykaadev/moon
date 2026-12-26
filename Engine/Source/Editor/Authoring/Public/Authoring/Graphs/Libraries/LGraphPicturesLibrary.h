#pragma once

#include "Authoring/Graphs/Types/FGraphPicture.h"
#include "Core/CoreMinimal.h"

// Places the boxes of a graph picture, and finds what is where in it. All sizes are in points at the zoom 1
class LGraphPicturesLibrary final
{
public: // Functions
    LGraphPicturesLibrary() = delete;

    /** The size of a box with a title and a detail, which every box of a graph in columns has */
    static constexpr FVector2 NodeSize = FGraphNodeView::PlainSize;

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

    /** The points of Link in Picture, through its bends */
    [[nodiscard]] static TArray<FVector2> MakeLine(const FGraphPicture& Picture, const FGraphLinkView& Link);

    /** The points of the arrow Link: straight from the edge of one box to that of the other, through its bends. Several arrows
     * between two boxes lie beside each other, and one from a box to itself goes around above it */
    [[nodiscard]] static TArray<FVector2> MakeArrow(const FGraphPicture& Picture, const FGraphLinkView& Link);

    /** The middle of the text of the arrow Link: on it, or beside it when another arrow lies next to it */
    [[nodiscard]] static FVector2 GetLabelPlace(const FGraphPicture& Picture, const FGraphLinkView& Link);

    /** Where a line from Start, a point in the box Node, to Toward leaves the box */
    [[nodiscard]] static FVector2 FindEdge(const FGraphNodeView& Node, FVector2 Start, FVector2 Toward);

    /** The box without pins whose edge is at Point, where a person starts an arrow, or IndexNone */
    [[nodiscard]] static int32 FindEdgeAt(const FGraphPicture& Picture, FVector2 Point);

    /** True for a link without bends whose end lies before its start, about as high. Its line goes below both boxes */
    [[nodiscard]] static bool GoesBack(const FGraphPicture& Picture, const FGraphLinkView& Link);

    /** The middle of the pin Pin of Node; that of its left or right side, as bInput says, for IndexNone */
    [[nodiscard]] static FVector2 GetPinPlace(const FGraphNodeView& Node, int32 Pin, bool bInput);

    /** Where the lines of the pin Pin of Node leave or reach its box: at the edge, as high as the pin */
    [[nodiscard]] static FVector2 GetLinkPlace(const FGraphNodeView& Node, int32 Pin, bool bInput);

    /** The pin at most Reach points from Point, with the box OutNode that has it, or IndexNone */
    [[nodiscard]] static int32 FindPinAt(const FGraphPicture& Picture, FVector2 Point, float Reach, int32& OutNode);

    /** The line at most Reach points from Point, or IndexNone */
    [[nodiscard]] static int32 FindLinkAt(const FGraphPicture& Picture, FVector2 Point, float Reach);

    /** The comment whose title is at Point, or IndexNone. The rest of a comment lets the mouse through to the graph */
    [[nodiscard]] static int32 FindCommentAt(const FGraphPicture& Picture, FVector2 Point);

    /** The ids of the boxes, and of the comments that lie in it as a whole, in the area between the corners A and B */
    [[nodiscard]] static TArray<FString> FindInside(const FGraphPicture& Picture, FVector2 A, FVector2 B);

    /** The ids of the boxes and comments that lie in the area between the corners Min and Max as a whole, without one that fills it */
    [[nodiscard]] static TArray<FString> FindWithin(const FGraphPicture& Picture, FVector2 Min, FVector2 Max);

    /** The index that a new bend at Point gets among the bends of Link, so that the line passes them in order */
    [[nodiscard]] static int32 FindBendPlace(const FGraphPicture& Picture, const FGraphLinkView& Link, FVector2 Point);

    /** The side of the mark at the top right of a box that shows the rest of it */
    static constexpr float MarkSize = 22.0f;

    /** The height of the title of a comment, by which a person moves it */
    static constexpr float CommentTitle = 24.0f;

    /** The side of the corner of a chosen comment, by which a person changes its size */
    static constexpr float CornerSize = 14.0f;

    /** How wide the edge of a box without pins is, from which a person drags an arrow */
    static constexpr float EdgeSize = 7.0f;

    /** The next larger zoom step than Zoom, or the next smaller one */
    [[nodiscard]] static float StepZoom(float Zoom, bool bLarger);

    /** The largest zoom step up to 1 that shows Size points in Room points */
    [[nodiscard]] static float FitZoom(FVector2 Size, FVector2 Room);

    /** The box whose mark that shows the rest of it is at Point, or IndexNone */
    [[nodiscard]] static int32 FindMarkAt(const FGraphPicture& Picture, FVector2 Point);

    /** The zoom that a graph opens with in Room, and the point in the middle: all of it, or its start when the text would be too small to read */
    [[nodiscard]] static float FindFirstView(const FGraphPicture& Picture, FVector2 Room, FVector2& OutCenter);

private: // Functions
    /** How far Point is from the line through Points */
    [[nodiscard]] static float GetDistance(const TArray<FVector2>& Points, FVector2 Point);

    /** How far the arrow Link lies beside the line between the middles of its boxes */
    [[nodiscard]] static FVector2 GetArrowShift(const FGraphPicture& Picture, const FGraphLinkView& Link);

    /** The places that the line of Link passes, with its start and its end */
    [[nodiscard]] static TArray<FVector2> GetStops(const FGraphPicture& Picture, const FGraphLinkView& Link);

    /** Adds the points of a curve after From to Points; Out and In say where it leaves and arrives */
    static void AddCurve(TArray<FVector2>& Points, FVector2 From, FVector2 Out, FVector2 In, FVector2 To);
};
