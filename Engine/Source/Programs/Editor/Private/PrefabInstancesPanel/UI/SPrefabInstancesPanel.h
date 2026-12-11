#pragma once

#include "CoreMinimal.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"
#include "PrefabInstancesPanel/Data/FPrefabInstancesData.h"

// The Instances panel (Scene.PrefabInstances): the instances of the prefab in the active tab,
// or of the selected instance's prefab, scene by scene; an instance of the open scene opens
// to show each value it overrides, with Revert and Apply to Prefab
class SPrefabInstancesPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::PrefabInstances;

    /** An Instances panel for InEditor */
    explicit SPrefabInstancesPanel(class MEditor& InEditor);

private:
    /** Draws the panel */
    void Draw();

    /** Draws the row of Instance, the Index-th of the view */
    void DrawInstance(const struct FPrefabInstanceView& Instance, int32 Index);

    /** Draws the rows of the values Instance, the Index-th of the view, overrides, each with Revert and Apply to Prefab */
    void DrawOverrides(const struct FPrefabInstanceView& Instance, int32 Index);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What the panel keeps between frames */
    FPrefabInstancesData Data;
};
