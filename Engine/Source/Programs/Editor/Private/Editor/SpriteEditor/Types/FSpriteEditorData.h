#pragma once

#include "Assets/Images/Types/FImage.h"
#include "Assets/Images/Types/FSpriteGrid.h"
#include "Assets/Images/Types/FSpriteSheet.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "UI/Types/FUICanvasView.h"

// How a picture is cut into pieces, in the order that the buttons show
enum class ESpriteCut : uint8
{
    Grid,   // Equal cells
    Shapes, // A box around each thing that is drawn
    Hand,   // Boxes that the mouse draws
};

// What the mouse does on the picture
enum class ESpriteDrag : uint8
{
    None,
    Draw,
    Move,
    Resize,
};

// A press of the left mouse button on the picture
struct FSpritePress final
{
    /** The pixel under the mouse, with its fraction */
    FVector2 Pixel;

    /** The keys that were held */
    bool bCtrl = false;
    bool bShift = false;
};

// The sprite editor's state. Its library writes it; its view reads it to draw
struct FSpriteEditorData final
{
    /** The texture that is open */
    FAssetId Asset;

    /** The pieces, with a change that is being made */
    FSpriteSheet Sheet;

    /** True when the asset file does not have the last change yet */
    bool bChanged = false;

    /** The chosen pieces, by their places; the last one shows its fields */
    TArray<int32> Selected;

    /** How it is cut, an ESpriteCut */
    int32 Cut = static_cast<int32>(ESpriteCut::Grid);

    /** The grid to cut with */
    FSpriteGrid Grid;

    /** The cells that the grid would cut, made again when the grid changes */
    TArray<FSpritePiece> Cells;

    /** True when Cells must be made again */
    bool bFindCells = true;

    /** True while the cells of the grid are drawn over the picture */
    bool bShowGrid = true;

    /** True while each piece's pivot is marked */
    bool bShowPivots = true;

    /** The picture's pixels, read for the first cut; null when they cannot be read */
    TSharedPtr<FImage> Image;

    /** The part of the picture that shows, in its pixels */
    FUICanvasView View;

    /** True while all of the picture shows, until a person moves or zooms it */
    bool bFit = true;

    /** The press of the last frame; it waits a frame, so that a field that is left stores its text in the old piece */
    TOptional<FSpritePress> Press;

    /** What the mouse does now */
    ESpriteDrag Drag = ESpriteDrag::None;

    /** The pixel that the drag started at, and the piece before it */
    FVector2 DragStart;
    FSpritePiece Before;

    /** True when the file changed during a drag, so it is read once the drag ended */
    bool bReadWaits = false;
};
