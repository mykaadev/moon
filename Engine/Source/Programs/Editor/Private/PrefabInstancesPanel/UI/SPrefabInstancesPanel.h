#pragma once

#include "CoreMinimal.h"
#include "PrefabInstancesPanel/Data/FPrefabInstancesData.h"

// The Instances panel (Scene.PrefabInstances): the instances of the prefab in the active tab,
// or of the selected instance's prefab, scene by scene; an instance of the open scene opens
// to show each value it overrides, with Revert and Apply to Prefab
class SPrefabInstancesPanel final
{
public: // Functions
    /** An Instances panel for InEditor */
    explicit SPrefabInstancesPanel(class MEditor& InEditor);

    /** Registers the panel */
    void Start();

    /** Removes the panel */
    void Stop();

private:
    /** Draws the panel */
    void Draw();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What the panel keeps between frames */
    FPrefabInstancesData Data;
};
