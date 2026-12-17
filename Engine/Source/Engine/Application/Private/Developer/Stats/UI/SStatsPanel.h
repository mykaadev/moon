#pragma once

#include "CoreMinimal.h"

// The Stats panel: frame timings and counters, one property row each
class SStatsPanel final
{
public: // Functions
    /** The panel of InTool */
    explicit SStatsPanel(class MStatsTool& InTool);

    /** Draws the panel, each frame while it is open */
    void Draw();

private: // Variables
    /** The tool, which finds the clock, the settings and the renderer */
    class MStatsTool& Tool;
};
