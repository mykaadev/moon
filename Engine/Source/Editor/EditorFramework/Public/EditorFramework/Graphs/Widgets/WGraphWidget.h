#pragma once

#include "Authoring/Graphs/Types/FGraphPicture.h"
#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"
#include "EditorFramework/Graphs/Types/FGraphViewState.h"

// Shows a graph: one that people look at, which scrolls, zooms and has a menu that modules can add to, or one that they change
class WGraphWidget final
{
public: // Functions
    WGraphWidget() = delete;

    /** The room for boxes in a graph of Size pixels, in points at the zoom 1, for LGraphPicturesLibrary::PlaceColumns */
    [[nodiscard]] static FVector2 GetRoom(FVector2 Size);

    /** The field that looks for a box, Width pixels wide. Enter goes to the next one, and Ctrl F over the graph types into it */
    static void DrawFind(const FGraphPicture& Picture, FGraphViewState& State, float Width);

    /** Draws Picture, a graph of the kind Kind, in Size pixels; the box clicked in this frame, or IndexNone */
    [[nodiscard]] static int32 Draw(FName Kind, class IEditorContext& Editor, const FGraphPicture& Picture, FGraphViewState& State, FVector2 Size);

    /** Draws Picture, a graph that a person changes, in Size pixels. State keeps what is chosen; the event says what the person
     * did, which the caller then does to the graph. Editing checks links and draws the values of inputs */
    [[nodiscard]] static FGraphEvent Edit(FGraphPicture Picture, FGraphViewState& State, FVector2 Size, const FGraphEditing& Editing);

private: // Variables
    /** The length of the head of an arrow, in points at the zoom 1 */
    static constexpr float ArrowHead = 11.0f;

private: // Functions
    /** Says what Node is, and its whole problem, which is often longer than it is wide */
    static void ShowTooltip(const FGraphNodeView& Node);

    /** Reads the mouse over an edited graph */
    [[nodiscard]] static FGraphEvent ReadMouse(const class WUICanvasWidget& Canvas, const FGraphPicture& Picture, FGraphViewState& State, bool bReadOnly);

    /** Starts what the left button does now that it went down over the graph */
    static void BeginDrag(const FGraphPicture& Picture, FGraphViewState& State, bool bReadOnly);

    /** Ends what the left button did, now that it went up */
    [[nodiscard]] static FGraphEvent EndDrag(const FGraphPicture& Picture, FGraphViewState& State);

    /** Moves the parts of Picture as the drag of State does, so that people see it before the graph changes */
    static void ShowDrag(FGraphPicture& Picture, const FGraphViewState& State);

    /** The arrow that State drags to the mouse from the edge of the box Start */
    [[nodiscard]] static FGraphEvent MakeDraggedArrow(const FGraphPicture& Picture, const FGraphViewState& State, int32 Start);

    /** The link that State drags to the mouse */
    [[nodiscard]] static FGraphEvent MakeDraggedLink(const FGraphPicture& Picture, const FGraphViewState& State);

    /** Draws the link or the area that State drags */
    static void DrawDrag(const class WUICanvasWidget& Canvas, const FGraphPicture& Picture, const FGraphViewState& State, const FUICanvasView& View,
        const FGraphEditing& Editing);

    /** Gives the texts on the arrows of Picture their sizes, with the font that they have */
    static void MeasureLabels(FGraphPicture& Picture);

    /** Draws the arrow Link, straight and with its text */
    static void DrawArrow(const class WUICanvasWidget& Canvas, const FGraphPicture& Picture, const FGraphLinkView& Link, const FGraphViewState& State, const FUICanvasView& View);

    /** Draws the head of an arrow whose end is at To */
    static void DrawArrowHead(const class WUICanvasWidget& Canvas, FVector2 From, FVector2 To, float Size, FColor Color);

    /** Draws the titled box Comment behind the boxes */
    static void DrawComment(const class WUICanvasWidget& Canvas, const FGraphCommentView& Comment, const FGraphViewState& State, const FUICanvasView& View);

    /** Draws the pins and the lines of Node, whose corner is at Min, and the fields of its inputs when Editing is not null */
    static void DrawPins(const class WUICanvasWidget& Canvas, const FGraphNodeView& Node, FVector2 Min, float Scale, bool bFaint, const FGraphEditing* Editing);

    /** Draws what stands beside Pin of Node, whose box starts at Min: its label, and its fields while no link ends at it */
    static void DrawPinText(const WUICanvasWidget& Canvas, const FGraphNodeView& Node, const FGraphPinView& Pin, FVector2 Min, float Scale, bool bFaint, const FGraphEditing* Editing);

    /** Draws the shape of Pin with its middle at Place: an arrow for one that runs, or else a circle */
    static void DrawPin(const class WUICanvasWidget& Canvas, const FGraphPinView& Pin, FVector2 Place, float Scale, FColor Color);

    /** Draws the background, the comments, the lines and the boxes, and the zoom when it is not 1. Editing is null for a graph to look at */
    static void DrawPicture(const class WUICanvasWidget& Canvas, const FGraphPicture& Picture, const FGraphViewState& State, const FUICanvasView& View, int32 Hovered,
        const FGraphEditing* Editing);

    /** Goes to the box that the find field found, when it is out of sight */
    static void ShowFound(const FGraphPicture& Picture, FGraphViewState& State, FVector2 Room);

    /** Reads the wheel: it zooms, or scrolls while bScrolls */
    static void ReadWheel(const class WUICanvasWidget& Canvas, FGraphViewState& State, FVector2 Room, bool bScrolls);

    /** Reads the keys that every graph has */
    static void ReadKeys(const class WUICanvasWidget& Canvas, FGraphViewState& State);

    /** Centers, fits, scrolls, zooms and drags the view, as the state, the mouse and the keys say */
    static void MoveView(const class WUICanvasWidget& Canvas, const FGraphPicture& Picture, FGraphViewState& State);

    /** Draws the line Link with View, whose zoom is in pixels; faint while the find field has text */
    static void DrawLink(const class WUICanvasWidget& Canvas, const FGraphPicture& Picture, const FGraphLinkView& Link, const FGraphViewState& State, const FUICanvasView& View);

    /** Draws the box Node, with View, whose zoom is in pixels */
    static void DrawNode(const class WUICanvasWidget& Canvas, const FGraphNodeView& Node, const FGraphViewState& State, const FUICanvasView& View, bool bHovered,
        const FGraphEditing* Editing);

    /** Draws the open menu of a box or of the graph */
    static void DrawMenu(FName Kind, class IEditorContext& Editor, const FGraphPicture& Picture, FGraphViewState& State);

    /** Goes to the next box after the one found last that has the text of the find field */
    static void GoToNext(const FGraphPicture& Picture, FGraphViewState& State);
};
