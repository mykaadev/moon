#pragma once

#include "CoreMinimal.h"

// The editor's menu bar, as the Main board draws it: Moon and the project, the menus, the play
// controls in the middle, and at the end the command palette, the agent's chip, Insights, the
// build configuration, Save, Build & Run and the layout; and the dialogs of a failed build and
// About. It only draws; the FMainWindow library builds what it shows and does what it asks
//
// Owner of:   nothing
// Writes:     Draw
// Reads:      nothing
// Events:     none
// Uses:       the editor, the FMainWindow library, the UI layer
// Saved:      nothing
class SEditorToolbar final
{
public: // Functions
    /** The menu bar of InEditor */
    explicit SEditorToolbar(class MEditor& InEditor);

    /** Draws the bar and its dialogs; call it each frame */
    void Draw();

private:
    /** Draws the menus */
    void DrawMenus();

    /** Draws a menu that the library built, and hands what was chosen back to it */
    void DrawMenu(const TArray<struct FMenuItem>& Items);

    /** Draws Play, Step and Stop, in the middle of what EndWidth leaves */
    void DrawPlayControls(float EndWidth);

    /** Draws the agent's chip, Width pixels wide */
    void DrawAgentChip(const struct FToolbarView& Bar, float Width);

    /** Draws the field-like button that opens the command palette, Width pixels wide */
    void DrawPaletteButton(float Width);

    /** Draws the dialogs of a failed build and About */
    void DrawDialogs();

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
