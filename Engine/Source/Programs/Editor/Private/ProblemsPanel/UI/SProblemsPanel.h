#pragma once

#include "CoreMinimal.h"

// The Problems panel (Debug.Problems): the edit world's references that point at nothing and
// sprites without a transform, each with Select and, when one exists, a fix. Its tab counts them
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
