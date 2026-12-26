#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/PrefabInstancesPanel/Types/FPrefabInstancesData.h"

// Draws the panel of MPrefabInstancesTool
class WPrefabInstancesPanelWidget final
{
public: // Functions
    /** Draws for MPrefabInstancesTool */
    explicit WPrefabInstancesPanelWidget(class MEditor& InEditor);

    /** Draws the panel */
    void Draw();

private:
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
