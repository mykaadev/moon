#pragma once

#include "CoreMinimal.h"

// Draws the Problems panel: the edit world's references that point at nothing and sprites
// without a transform, each with Select and, when one exists, a fix
class SProblemsPanel final
{
public: // Functions
    /** The panel of the problems of InEditor */
    explicit SProblemsPanel(class MEditor& InEditor);

    /** Draws the panel */
    void Draw();

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
