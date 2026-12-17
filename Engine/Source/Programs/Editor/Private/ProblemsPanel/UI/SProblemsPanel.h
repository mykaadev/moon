#pragma once

#include "CoreMinimal.h"

// Draws the Problems panel: dangling references and sprites without a transform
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
