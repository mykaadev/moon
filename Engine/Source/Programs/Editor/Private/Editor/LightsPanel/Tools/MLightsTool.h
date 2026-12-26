#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/LightsPanel/Types/FLightsData.h"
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

private: // Functions
    /** Draws the panel */
    void Draw();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What the panel keeps between frames */
    FLightsData Data;
};
