#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUICanvasView.h"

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

    /** True to type into the find field in the next frame */
    bool bFocusFind = false;

    /** The turn of the wheel that is not a whole zoom step yet, as a touchpad gives it */
    float ZoomTurn = 0.0f;

    /** How far the mouse moved since a button went down, in pixels; a small move is still a click */
    float Dragged = 0.0f;
};
