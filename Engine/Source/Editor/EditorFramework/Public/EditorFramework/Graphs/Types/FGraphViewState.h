#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Graphs/Types/GraphTypes.h"
#include "UI/Types/FUICanvasView.h"

// How a tool looks at its graph: where, how large, what is found and what is chosen
struct FGraphViewState final
{
    /** The part of the graph that shows, in points at the zoom 1 */
    FUICanvasView View;

    /** The text that the find field looks for; boxes without it are faint */
    FString Find;

    /** The id of the box that find stopped at, or empty */
    FString Found;

    /** True to move the view in the next frame when the box that find stopped at is out of sight */
    bool bGoToFound = false;

    /** The id of the box whose menu is open, or empty for the menu of the canvas */
    FString MenuNode;

    /** True while the view stays in the middle, until a person moves or zooms it */
    bool bCentered = true;

    /** True to show all of the graph in the next frame */
    bool bFit = false;

    /** The room that all of a graph with an editor was fitted into, in points. The view fits again when the room changes, until a person touches the graph */
    TOptional<FVector2> FittedRoom;

    /** True after a person asked for all of it, however small that is */
    bool bShowsAll = false;

    /** True to type into the find field in the next frame */
    bool bFocusFind = false;

    /** The turn of the wheel that is not a whole zoom step yet, as a touchpad gives it */
    float ZoomTurn = 0.0f;

    /** How far the mouse moved since a button went down, in pixels; a small move is still a click */
    float Dragged = 0.0f;

    /** The ids of the chosen parts, the one chosen last at the end */
    TArray<FString> Chosen;

    /** What the left button does since it went down */
    EGraphDrag Drag = EGraphDrag::None;

    /** Where it went down and where the mouse is now, in points at the zoom 1 */
    FVector2 DragStart;
    FVector2 DragEnd;

    /** The parts that move with the mouse, also those in a chosen comment */
    TArray<FString> Moving;

    /** The box and the index of the pin that a new link starts at, or the id of the link or comment that changes, with the index
     * of its bend */
    FString DragPart;
    int32 DragIndex = IndexNone;

    /** The end of a link that was dropped on the empty canvas. It shows until the caller resets this, such as when its menu closes */
    TOptional<FVector2> Dropped;
};
