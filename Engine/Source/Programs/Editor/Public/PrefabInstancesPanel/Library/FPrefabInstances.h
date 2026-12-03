#pragma once

#include "CoreMinimal.h"
#include "PrefabInstancesPanel/Data/FPrefabInstancesData.h"
#include "PrefabInstancesPanel/PrefabInstancesPanelTypes.h"

// The Instances panel's library: the instances of the prefab in the active tab, or of the
// selected instance's prefab, with what each overrides; and reverting or applying one value.
// The open scene's instances show their overrides; other scenes show how many they hold
class FPrefabInstances final
{
public: // Functions
    FPrefabInstances() = delete;

    /** What the panel shows */
    [[nodiscard]] static FPrefabInstancesView GetView(FPrefabInstancesData& Data, class MEditor& Editor);

    /** Makes what the panel shows for Key */
    [[nodiscard]] static FPrefabInstancesView MakeView(FPrefabInstancesData& Data, class MEditor& Editor, const struct FPrefabInstancesKey& Key);

    /** Shows or hides the overrides of the instance at Index of the view */
    static void ToggleExpanded(FPrefabInstancesData& Data, class MEditor& Editor, int32 Index);

    /** Shows the scene's tab and selects the instance at Index of the view */
    static void Select(FPrefabInstancesData& Data, class MEditor& Editor, int32 Index);

    /** Takes the value Row of the instance at Index back to the prefab's, through prefab.revert */
    static void Revert(FPrefabInstancesData& Data, class MEditor& Editor, int32 Index, int32 Row);

    /** Writes the value Row of the instance at Index into the prefab, through prefab.apply; every instance that did not override it follows */
    static void Apply(FPrefabInstancesData& Data, class MEditor& Editor, int32 Index, int32 Row);
};
