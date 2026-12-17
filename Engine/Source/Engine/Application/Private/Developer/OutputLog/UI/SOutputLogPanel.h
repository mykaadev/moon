#pragma once

#include "CoreMinimal.h"

// The Output Log panel; its tool holds the lines and filters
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
