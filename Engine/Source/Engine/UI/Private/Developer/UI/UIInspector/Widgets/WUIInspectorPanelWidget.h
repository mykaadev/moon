#pragma once

#include "Core/CoreMinimal.h"

// The UI Inspector panel: widget tree, picked widget details and style tokens
class WUIInspectorPanelWidget final
{
public: // Functions
    /** The panel of InTool */
    explicit WUIInspectorPanelWidget(class MUIInspectorTool& InTool);

    /** Draws the panel, each frame while it is open */
    void Draw();

private:
    /** Draws the Pick and Open Code tools */
    void DrawToolbar();

    /** Draws the widget tree opened down to Shown; a click picks a row */
    [[nodiscard]] int32 DrawTree(TArrayView<const struct FUIWidgetRecord> Widgets, TArrayView<const int32> Shown);

    /** While picking, a clear layer over the window; click picks, Esc ends */
    void DrawPickLayer(TArrayView<const struct FUIWidgetRecord> Widgets, TArrayView<const int32> Under, bool bMouseOnPanel);

    /** Opens Line of File in the code editor, and tells how that went */
    void OpenCode(FStringView File, int32 Line) const;

    /** A row of the facts table named Label, with a link that opens Line of File */
    void DrawCodeRow(FStringView Label, FStringView File, int32 Line) const;

    /** Marks Widget on top of everything: its box, its padding band and a label */
    static void DrawHighlight(const struct FUIWidgetRecord& Widget);

    /** Draws the box, padding, state and code line of Widget */
    void DrawFacts(const struct FUIWidgetRecord& Widget) const;

    /** Draws the style tokens Widget reads, each with a value field and reset */
    void DrawStyle(const struct FUIWidgetRecord& Widget);

private: // Variables
    /** The tool the panel draws */
    class MUIInspectorTool& Tool;
};
