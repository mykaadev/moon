#pragma once

#include "CoreMinimal.h"

// Draws the editor's scene dialogs: Open Scene, Save Scene As, save before closing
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

    /** Draws Save Scene As while it is open */
    void DrawSaveAs();

    /** Draws Open Scene while it is open */
    void DrawOpen();

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
