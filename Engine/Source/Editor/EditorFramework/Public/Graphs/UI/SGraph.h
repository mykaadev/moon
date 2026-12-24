#pragma once

#include "CoreMinimal.h"
#include "Graphs/Data/FGraphPicture.h"
#include "Graphs/Data/FGraphViewState.h"
#include "Strings/FName.h"

// Shows a graph that people look at: it scrolls, zooms and finds, and each box has a menu that modules can add to
class SGraph final
{
public: // Functions
    SGraph() = delete;

    /** The room for boxes in a graph of Size pixels, in points at the zoom 1, for FGraphPictures::PlaceColumns */
    [[nodiscard]] static FVector2 GetRoom(FVector2 Size);

    /** The field that looks for a box, Width pixels wide. Enter goes to the next one, and Ctrl F over the graph types into it */
    static void DrawFind(const FGraphPicture& Picture, FGraphViewState& State, float Width);

    /** Draws Picture, a graph of the kind Kind, in Size pixels; the box clicked in this frame, or IndexNone */
    [[nodiscard]] static int32 Draw(FName Kind, class MEditorContext& Editor, const FGraphPicture& Picture, FGraphViewState& State, FVector2 Size);

private: // Functions
    /** Centers, fits, scrolls, zooms and drags the view, as the state, the mouse and the keys say */
    static void MoveView(const class SUICanvas& Canvas, const FGraphPicture& Picture, FGraphViewState& State);

    /** Draws the line Link with View, whose zoom is in pixels; faint while the find field has text */
    static void DrawLink(const class SUICanvas& Canvas, const FGraphPicture& Picture, const FGraphLinkView& Link, const FUICanvasView& View, bool bFaint);

    /** Draws the box Node, with View, whose zoom is in pixels */
    static void DrawNode(const class SUICanvas& Canvas, const FGraphNodeView& Node, const FGraphViewState& State, const FUICanvasView& View, bool bHovered);

    /** Draws the open menu of a box or of the graph */
    static void DrawMenu(FName Kind, class MEditorContext& Editor, const FGraphPicture& Picture, FGraphViewState& State);

    /** Goes to the next box after the one found last that has the text of the find field */
    static void GoToNext(const FGraphPicture& Picture, FGraphViewState& State);
};
