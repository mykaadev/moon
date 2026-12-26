#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/PrefabInstancesPanel/Types/FPrefabInstancesData.h"
#include "Editor/PrefabInstancesPanel/Types/PrefabInstancesPanelTypes.h"

// The instances of the prefab in the active tab, with their overrides
class LPrefabInstancesLibrary final
{
public: // Functions
    LPrefabInstancesLibrary() = delete;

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

    /** Writes the value Row of the instance at Index into the prefab through prefab.apply */
    static void Apply(FPrefabInstancesData& Data, class MEditor& Editor, int32 Index, int32 Row);

private:
    /** The prefab the panel shows: the active tab's, or the selected instance's */
    [[nodiscard]] static FAssetId FindPrefab(class MEditor& Editor);

    /** The instance roots of Prefab in the scene, by name */
    [[nodiscard]] static TArray<class FEntity> FindInstances(class MEditor& Editor, FAssetId Prefab);

    /** What the instances in the other scenes depend on now */
    [[nodiscard]] static struct FPrefabScenesKey MakeScenesKey(class MEditor& Editor);

    /** Looks up the other scenes that hold instances of the key's prefab, unless Key is still the same */
    static void RefreshOtherScenes(FPrefabInstancesData& Data, class MEditor& Editor, const struct FPrefabScenesKey& Key);

    /** The overrides of the instance at Index in the open scene; nothing when there is none */
    [[nodiscard]] static TArray<struct FPrefabOverride> GetOverrides(class MEditor& Editor, int32 Index);

    /** Runs Id on the scene and reports its error; an unchanged prefab tab then reopens */
    static void Run(class MEditor& Editor, FStringView Id, const class FCommandArguments& Arguments);
};
