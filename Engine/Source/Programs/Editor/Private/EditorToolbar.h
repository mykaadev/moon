#pragma once

#include "CoreMinimal.h"

// The editor's menu bar: Moon and the project's name, the File, Entity and Window menus, the
// play controls (Play or Pause, Step, Stop) in the middle, and the layout at the end
//
// Owner of:   nothing
// Writes:     nothing; the controls call the editor
// Reads:      nothing outside the editor
// Events:     none
// Uses:       the editor, the UI layer
// Saved:      nothing
class SEditorToolbar final
{
public: // Functions
    /** The toolbar of InEditor */
    explicit SEditorToolbar(class MEditor& InEditor);

    /** Draws the menu bar. The editor calls it once per frame */
    void Draw();

private:
    /** Draws Play or Pause, Step and Stop, in a framed group that turns amber while the game plays */
    void DrawPlayControls();

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
