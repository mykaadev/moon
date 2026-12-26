#pragma once

#include "Core/CoreMinimal.h"

// Draws the sprite editor: the picture with its pieces, and the table of them
class WSpriteEditorWidget final
{
public: // Functions
    /** Draws InData for InEditor */
    WSpriteEditorWidget(class MEditor& InEditor, struct FSpriteEditorData& InData);

    /** Draws the picture and the table, Size pixels big */
    void Draw(FVector2 Size);

    /** Draws the buttons that set the pivot of every chosen piece */
    void DrawPivots();

private:
    /** Draws the ways to cut, what shows, and the picture's size */
    void DrawBar(FVector2 PictureSize);

    /** Draws the picture of the texture with its pieces, and the mouse's work on it */
    void DrawPicture(const class ATextureAsset& Picture);

    /** Draws the pieces and the grid's cells; Corner is where the picture starts */
    void DrawPieces(const class WUICanvasWidget& Canvas, FVector2 Corner, float Scale) const;

    /** Zooms, moves the view, and picks and draws pieces with the mouse */
    void HandleMouse(const class WUICanvasWidget& Canvas, FVector2 Corner, float Scale, FVector2 PictureSize);

    /** Chooses what Press hit on the picture drawn at Scale, and starts to draw, move or resize a piece there */
    void RunPress(const struct FSpritePress& Press, float Scale);

    /** Chooses the piece at Index; Ctrl adds it and Shift takes all up to it */
    void PickByMouse(int32 Index, bool bCtrl, bool bShift);

    /** Draws the table of the pieces with what can be made of the chosen ones */
    void DrawTable(FVector2 Size);

    /** Draws a button for each thing that modules make of a whole sheet, such as animations */
    void DrawSheetButtons();

    /** Draws the menu of a piece and runs the keys */
    void RunActions();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What to draw */
    struct FSpriteEditorData& Data;

    /** True to open the menu of the chosen pieces */
    bool bOpenMenu = false;
};
