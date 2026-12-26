#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/PrefabInstancesPanel/Types/FPrefabInstancesData.h"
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

private:
    /** Draws the panel */
    void Draw();

    /** Draws the row of Instance, the Index-th of the view */
    void DrawInstance(const struct FPrefabInstanceView& Instance, int32 Index);

    /** Draws the rows of the values Instance, the Index-th of the view, with Revert and Apply */
    void DrawOverrides(const struct FPrefabInstanceView& Instance, int32 Index);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What the panel keeps between frames */
    FPrefabInstancesData Data;
};
