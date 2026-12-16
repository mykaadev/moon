#pragma once

#include "CoreMinimal.h"

// Draws the editor's scene dialogs: Open Scene, with a list of the project's scenes; Save Scene as,
// which asks for a name; "Save changes before closing?", with Save All, Don't Save and Cancel; and
// "Changed on disk", which asks whose changes to keep
class SSceneDialogs final
{
public: // Functions
    /** The dialogs of InEditor */
    explicit SSceneDialogs(class MEditor& InEditor);

    /** Draws the open dialog, each frame */
    void Draw();

private:
    /** Draws "Save changes before closing?" while it is open */
    void DrawSavePrompt();

    /** Draws "Changed on disk" while it is open */
    void DrawConflictPrompt();

    /** Draws Save Scene as while it is open */
    void DrawSaveAs();

    /** Draws Open Scene while it is open */
    void DrawOpen();

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
