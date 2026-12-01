#pragma once

#include "CoreMinimal.h"

// The status bar along the bottom edge of the editor: what the editor is doing (Ready,
// Playing, Paused, Building with its progress, Build failed), the level and its number of
// entities, then the build of the editor (its configuration and compiler) and the branch
// of the project's repository
//
// Owner of:   the branch name, read once
// Writes:     Draw
// Reads:      nothing
// Events:     none
// Uses:       the editor, the UI layer
// Saved:      nothing
class SEditorStatusBar final
{
public: // Functions
    /** The status bar of InEditor */
    explicit SEditorStatusBar(class MEditor& InEditor);

    /** Draws the bar; call it each frame, before the drawer */
    void Draw();

    /** The editor's own build, such as "Development · GCC 16.2" */
    [[nodiscard]] static FString GetBuildText();

private:
    /** The branch of the repository that holds Directory, from its .git/HEAD, or empty */
    [[nodiscard]] static FString FindBranch(FStringView Directory);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The branch of the project's repository, or empty */
    FString Branch;
};
