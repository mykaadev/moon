#pragma once

#include "CoreMinimal.h"
#include "Developer/UIInspector/Data/FUIInspectorData.h"

// The UI Inspector panel: the tree of windows and widgets of the last frame, opened down to the
// picked widget, and that widget's box, padding, state, the line of code that drew it and the
// style tokens it reads, which the user can change for as long as the program runs. It marks
// the widget on the screen and, while picking, the one under the mouse; it keeps the widgets
// recording while it is open
class SUIInspectorPanel final
{
public: // Functions
    /** Draws the panel, each frame while it is open */
    void Draw();

    /** The panel's state, which only the FUIInspector library writes */
    [[nodiscard]] FUIInspectorData& GetData() { return Data; }

private:
    /** Draws the Pick and Open Code tools */
    void DrawToolbar();

    /** Draws the widget tree, opened down to Shown; a click on a row picks its widget. Returns the widget of the row under the mouse, or -1 */
    [[nodiscard]] int32 DrawTree(TArrayView<const struct FUIWidgetRecord> Widgets, TArrayView<const int32> Shown);

    /** While picking: a clear layer over the whole window, except this panel, whose click picks the widget at the end of Under and whose Esc ends the pick */
    void DrawPickLayer(TArrayView<const struct FUIWidgetRecord> Widgets, TArrayView<const int32> Under);

    /** Opens Line of File in the code editor, and tells how that went */
    static void OpenCode(FStringView File, int32 Line);

    /** A row of the facts table named Label, with a link that opens Line of File */
    static void DrawCodeRow(FStringView Label, FStringView File, int32 Line);

    /** Marks Widget on top of everything: its box, the band of its padding and a label with its kind and id */
    static void DrawHighlight(const struct FUIWidgetRecord& Widget);

    /** Draws the box, padding, state and code line of Widget */
    static void DrawFacts(const struct FUIWidgetRecord& Widget);

    /** Draws the style tokens Widget reads, each with its value in a field that changes it at once, and a reset for each change */
    void DrawStyle(const struct FUIWidgetRecord& Widget);

private: // Variables
    /** The panel's state */
    FUIInspectorData Data;

    /** The top-left corner of the panel's window in the last frame, in pixels */
    FVector2 PanelMin = FVector2::Zero();

    /** The bottom-right corner of the panel's window in the last frame, in pixels */
    FVector2 PanelMax = FVector2::Zero();
};
