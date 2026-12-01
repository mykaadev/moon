#pragma once

#include "CoreMinimal.h"

// The editor's menu bar: Moon and the project's name, the File, Edit, Entity and Window menus,
// the play controls (Play or Pause, Step, Stop) in the middle, then the field that opens the
// command palette, Insights and the layout. Menu items and controls run commands, so they
// show the commands' shortcuts and grey out while a command cannot run
//
// Owner of:   nothing
// Writes:     nothing; the controls run the editor's commands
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
    /** Draws Play or Pause, Step and Stop, in a framed group that turns amber while the game plays, in the middle of the room left before the last EndWidth pixels */
    void DrawPlayControls(float EndWidth);

    /** Draws a menu item that runs the command Id, with its title or Label, its shortcut, and greyed while it cannot run */
    void CommandMenuItem(FStringView Id, FStringView Label = "");

    /** Draws the "Run a command…" field, Width pixels wide, which opens the command palette */
    void DrawPaletteButton(float Width);

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
