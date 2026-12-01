#pragma once

#include "CoreMinimal.h"

// The Problems panel (Debug.Problems): the edit world's references that point at nothing and
// sprites without a transform, each with Select and, when one exists, a fix. Its tab counts them
//
// Owner of:   nothing
// Writes:     Start, Stop
// Reads:      nothing
// Events:     none
// Uses:       the editor's problems and commands, the UI layer
// Saved:      nothing
class SProblemsPanel final
{
public: // Functions
    /** A Problems panel for InEditor */
    explicit SProblemsPanel(class MEditor& InEditor);

    /** Registers the panel */
    void Start();

    /** Removes the panel */
    void Stop();

private:
    /** Draws the panel */
    void Draw();

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
