#pragma once

#include "CoreMinimal.h"

// The UI Inspector panel: the tree of windows and widgets of the last frame, opened down to the
// picked widget, and that widget's box, padding, state, the line of code that drew it and the
// style tokens it reads, which the user can change for as long as the program runs. It marks
// the widget on the screen and, while picking, the one under the mouse. Its tool holds what it
// shows and does what its controls ask
class SUIInspectorPanel final
{
public: // Functions
    /** The panel of InTool */
    explicit SUIInspectorPanel(class MUIInspectorTool& InTool);

    /** Draws the panel, each frame while it is open */
    void Draw();

private:
    /** Draws the Pick and Open Code tools */
    void DrawToolbar();

    /** Draws the widget tree, opened down to Shown; a click on a row picks its widget. Returns the widget of the row under the mouse, or -1 */
    [[nodiscard]] int32 DrawTree(TArrayView<const struct FUIWidgetRecord> Widgets, TArrayView<const int32> Shown);

    /** While picking: a clear layer over the whole window, except this panel when bMouseOnPanel, whose click picks the widget at the end of Under and whose Esc ends the pick */
    void DrawPickLayer(TArrayView<const struct FUIWidgetRecord> Widgets, TArrayView<const int32> Under, bool bMouseOnPanel);

    /** Opens Line of File in the code editor, and tells how that went */
    void OpenCode(FStringView File, int32 Line) const;

    /** A row of the facts table named Label, with a link that opens Line of File */
    void DrawCodeRow(FStringView Label, FStringView File, int32 Line) const;

    /** Marks Widget on top of everything: its box, the band of its padding and a label with its type and id */
    static void DrawHighlight(const struct FUIWidgetRecord& Widget);

    /** Draws the box, padding, state and code line of Widget */
    void DrawFacts(const struct FUIWidgetRecord& Widget) const;

    /** Draws the style tokens Widget reads, each with its value in a field that changes it at once, and a reset for each change */
    void DrawStyle(const struct FUIWidgetRecord& Widget);

private: // Variables
    /** The tool the panel draws */
    class MUIInspectorTool& Tool;
};
