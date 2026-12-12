#pragma once

#include "CoreMinimal.h"

// The Output Log panel: the level and text filters, Clear, and the kept log lines. Its tool holds
// the lines and the filters
class SOutputLogPanel final
{
public: // Functions
    /** The panel of InTool */
    explicit SOutputLogPanel(class MOutputLogTool& InTool);

    /** Draws the panel, each frame while it is open */
    void Draw();

private: // Variables
    /** The tool, which holds the lines and the filters */
    class MOutputLogTool& Tool;
};
