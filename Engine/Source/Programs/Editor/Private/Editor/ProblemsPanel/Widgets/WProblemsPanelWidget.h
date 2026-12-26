#pragma once

#include "Core/CoreMinimal.h"

// Draws the Problems panel: dangling references and sprites without a transform
class WProblemsPanelWidget final
{
public: // Functions
    /** The panel of the problems of InEditor */
    explicit WProblemsPanelWidget(class MEditor& InEditor);

    /** Draws the panel */
    void Draw();

private: // Variables
    /** The editor */
    class MEditor& Editor;
};
