#pragma once

#include "Core/CoreMinimal.h"

// Draws the widget editor: the list of widgets with the values to show, and the screen itself
class WWidgetEditorWidget final
{
public: // Functions
    /** Draws InData for InEditor */
    WWidgetEditorWidget(class MEditor& InEditor, struct FWidgetEditorData& InData);

    /** Draws the list and the screen, Size pixels big */
    void Draw(FVector2 Size);

    /** Draws the nine places and the whole that the chosen widget can keep to */
    void DrawAnchors();

private:
    /** Draws the widgets as a tree, with the button that adds one */
    void DrawList(FVector2 Size);

    /** Draws the row of the widget at Index; a click chooses it and a drag puts it in another */
    void DrawRow(int32 Index);

    /** Draws a field for each name that the widgets give, with the value to show for it */
    void DrawPreviewValues(FVector2 Size);

    /** Draws the field of one name */
    void DrawPreviewValue(const struct FWidgetPreviewView& Name);

    /** Draws the sizes to look at and the safe area's switch, then the screen */
    void DrawScreen(FVector2 Size);

    /** Draws the screen at Resolution, as big as fits, and the mouse's work on it */
    void DrawPicture(FVector2 Resolution);

    /** Draws the chosen widget's outline, its anchor and the handle that resizes it */
    void DrawSelection(const class WUICanvasWidget& Picture) const;

    /** Chooses, moves and resizes widgets with the mouse on the picture at Corner of Canvas */
    void HandleMouse(const class WUICanvasWidget& Canvas, FVector2 Corner);

    /** Draws the menus that a button or a right-click opened */
    void DrawMenus();

    /** Runs Del, Ctrl D and the arrow keys */
    void RunKeys();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What to draw */
    struct FWidgetEditorData& Data;

    /** The menu that opens after the widgets are drawn; empty for none */
    FStringView OpenMenu;
};
