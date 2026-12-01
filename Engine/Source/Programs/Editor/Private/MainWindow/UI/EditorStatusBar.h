#pragma once

#include "CoreMinimal.h"

// The editor's status bar: what the editor does (Ready, Playing, Paused, Building with its
// progress, Build failed), the scene and its entities, the editor's own configuration and
// compiler, and the branch of the project's repository. It only draws what the FMainWindow
// library describes
//
// Owner of:   nothing
// Writes:     Draw
// Reads:      nothing
// Events:     none
// Uses:       the editor, the FMainWindow library, the UI layer
// Saved:      nothing
class SEditorStatusBar final
{
public: // Functions
    /** The status bar of InEditor */
    explicit SEditorStatusBar(class MEditor& InEditor);

    /** Draws the bar; call it each frame */
    void Draw();

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
