#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/PrefabInstancesPanel/Widgets/WPrefabInstancesPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The Instances panel (Scene.PrefabInstances): instances of the prefab in view, with overrides
class MPrefabInstancesTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::PrefabInstances;

    /** An Instances panel for InEditor */
    explicit MPrefabInstancesTool(class MEditor& InEditor);

private: // Variables
    /** Draws the panel */
    WPrefabInstancesPanelWidget Widget;
};
