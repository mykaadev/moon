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

    /** The width of the widest line drawn since the filters changed, so that the scroll bar below keeps its size */
    float Width = 0.0f;
};
