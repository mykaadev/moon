#pragma once

#include "CoreMinimal.h"

// The Stats panel: the program's frame timings and counters, one property row each
class SStatsPanel final
{
public: // Functions
    /** The panel of InApplication */
    explicit SStatsPanel(class MApplication& InApplication);

    /** Draws the panel, each frame while it is open */
    void Draw();

private: // Variables
    /** The application the rows describe */
    class MApplication& Application;
};
