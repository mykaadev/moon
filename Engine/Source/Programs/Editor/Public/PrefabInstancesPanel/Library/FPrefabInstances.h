#pragma once

#include "CoreMinimal.h"
#include "Panels/FEditorPanels.h"
#include "PrefabInstancesPanel/Data/FPrefabInstancesData.h"
#include "PrefabInstancesPanel/PrefabInstancesPanelTypes.h"

// The instances of the prefab in the active tab, or of the selected instance's prefab, with what
// each overrides; and reverting or applying one value
class FPrefabInstances final
{
public: // Functions
    FPrefabInstances() = delete;

    /** The id of the Prefab Instances panel */
    static constexpr FStringView PanelId = FEditorPanels::PrefabInstances.GetText();

    /** What the panel shows */
    [[nodiscard]] static FPrefabInstancesView GetView(FPrefabInstancesData& Data, class MEditor& Editor);

    /** Makes what the panel shows for Key */
    [[nodiscard]] static FPrefabInstancesView MakeView(
        FPrefabInstancesData& Data, class MEditor& Editor, const struct FPrefabInstancesKey& Key);

    /** Shows or hides the overrides of the instance at Index of the view */
    static void ToggleExpanded(FPrefabInstancesData& Data, class MEditor& Editor, int32 Index);

    /** Shows the scene's tab and selects the instance at Index of the view */
    static void Select(FPrefabInstancesData& Data, class MEditor& Editor, int32 Index);

    /** Takes the value Row of the instance at Index back to the prefab's, through prefab.revert */
    static void Revert(FPrefabInstancesData& Data, class MEditor& Editor, int32 Index, int32 Row);

    /**
     * Writes the value Row of the instance at Index into the prefab, through prefab.apply; every instance that did not
     * override it follows
     */
    static void Apply(FPrefabInstancesData& Data, class MEditor& Editor, int32 Index, int32 Row);

private:
    /** The prefab the panel shows: the active tab's, or the selected instance's; none when there is neither */
    [[nodiscard]] static FAssetId FindPrefab(class MEditor& Editor);

    /** The instance roots of Prefab in the scene, by name */
    [[nodiscard]] static TArray<class MEntity> FindInstances(class MEditor& Editor, FAssetId Prefab);

    /** The other scenes that hold instances of the key's prefab, looked up again after a command or a reload */
    static void RefreshOtherScenes(FPrefabInstancesData& Data, class MEditor& Editor, const struct FPrefabInstancesKey& Key);

    /** The overrides of the instance at Index of the open scene's instances, or nothing when there is no such instance */
    [[nodiscard]] static TArray<struct FPrefabOverride> GetOverrides(class MEditor& Editor, int32 Index);

    /** Runs Id on the scene and reports its error; a prefab tab with no unsaved changes then reopens, as its files may have changed */
    static void Run(class MEditor& Editor, FStringView Id, const class MCommandArguments& Arguments);
};
