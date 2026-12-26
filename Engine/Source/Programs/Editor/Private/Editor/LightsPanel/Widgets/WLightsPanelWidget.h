#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/LightsPanel/Types/FLightsData.h"

// Draws the panel of MLightsTool
class WLightsPanelWidget final
{
public: // Functions
    /** Draws for MLightsTool */
    explicit WLightsPanelWidget(class MEditor& InEditor);

    /** Draws the panel */
    void Draw();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What the panel keeps between frames */
    FLightsData Data;
};
