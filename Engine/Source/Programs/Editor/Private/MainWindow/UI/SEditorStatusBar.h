#pragma once

#include "CoreMinimal.h"

// The editor's status bar: what the editor does, the scene and its entities, the editor's build
// and the project's branch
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
