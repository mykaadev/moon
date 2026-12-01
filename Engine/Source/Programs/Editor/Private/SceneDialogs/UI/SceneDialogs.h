#pragma once

#include "CoreMinimal.h"

// The editor's scene dialogs: Open Scene, with a list of the project's scenes; Save Scene as,
// which asks for a name; and "Save changes before closing?", with Save All, Don't Save and
// Cancel. It only draws; what they do is the FSceneDialogs library's, over the editor's
// FSceneDialogsData
//
// Owner of:   nothing
// Writes:     Draw
// Reads:      nothing
// Events:     none
// Uses:       the editor, the FSceneDialogs library, the UI layer
// Saved:      nothing
class SSceneDialogs final
{
public: // Functions
    /** The dialogs of InEditor */
    explicit SSceneDialogs(class MEditor& InEditor);

    /** Draws the open dialog; call it every frame */
    void Draw();

private:
    /** Draws "Save changes before closing?" while it is open */
    void DrawSavePrompt();

    /** Draws Save Scene as while it is open */
    void DrawSaveAs();

    /** Draws Open Scene while it is open */
    void DrawOpen();

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
