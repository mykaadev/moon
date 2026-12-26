#pragma once

#include "Core/CoreMinimal.h"

// The Stats panel: frame timings and counters, one property row each
class WStatsPanelWidget final
{
public: // Functions
    /** The panel of InTool */
    explicit WStatsPanelWidget(class SStatsToolSubsystem& InTool);

    /** Draws the panel, each frame while it is open */
    void Draw();

private: // Variables
    /** The tool, which finds the clock, the settings and the renderer */
    class SStatsToolSubsystem& Tool;
};
