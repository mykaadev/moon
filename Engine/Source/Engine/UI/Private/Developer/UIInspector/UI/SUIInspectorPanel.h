#pragma once

#include "CoreMinimal.h"
#include "Developer/UIInspector/Data/FUIInspectorData.h"

// The UI Inspector panel: the tree of windows and widgets of the last frame, opened down to the
// picked widget, and that widget's box, padding, state and the line of code that drew it. It
// keeps the widgets recording while it is open
class SUIInspectorPanel final
{
public: // Functions
    /** Draws the panel, each frame while it is open */
    void Draw();

    /** The panel's state, which only the FUIInspector library writes */
    [[nodiscard]] FUIInspectorData& GetData() { return Data; }

private:
    /** Draws the Pick and Open Code tools */
    void DrawToolbar(TArrayView<const struct FUIWidgetRecord> Widgets, TArrayView<const int32> Picked);

    /** Draws the widget tree; a click on a row picks its widget */
    void DrawTree(TArrayView<const struct FUIWidgetRecord> Widgets, TArrayView<const int32> Picked);

    /** Draws the box, padding, state and code line of Widget */
    static void DrawFacts(const struct FUIWidgetRecord& Widget);

private: // Variables
    /** The panel's state */
    FUIInspectorData Data;
};
