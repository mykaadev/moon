#pragma once

#include "CoreMinimal.h"
#include "LightsPanel/Data/FLightsData.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"

// The Lights panel (Scene.Lights): every light of the scene in a table, to change or turn off
class SLightsPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::Lights;

    /** A Lights panel for InEditor */
    explicit SLightsPanel(class MEditor& InEditor);

private: // Functions
    /** Draws the panel */
    void Draw();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What the panel keeps between frames */
    FLightsData Data;
};
