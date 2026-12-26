#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/LightsPanel/Widgets/WLightsPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The Lights panel (Scene.Lights): every light of the scene in a table, to change or turn off
class MLightsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::Lights;

    /** A Lights panel for InEditor */
    explicit MLightsTool(class MEditor& InEditor);

private: // Variables
    /** Draws the panel */
    WLightsPanelWidget Widget;
};
