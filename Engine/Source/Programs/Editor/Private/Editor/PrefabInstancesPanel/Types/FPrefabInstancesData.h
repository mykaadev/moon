#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Editor/PrefabInstancesPanel/Types/PrefabInstancesPanelTypes.h"
#include "World/Types/FEntityId.h"

// What the instances in the scenes that are not open depend on; their files are read again only when any of it changes
struct FPrefabScenesKey final
{
    /** The prefab shown */
    FAssetId Prefab;

    /** The open scene, whose own instances are listed apart; not valid while it is untitled */
    FAssetId Scene;

    /** The registry's scans; an asset that is added, removed, moved or renamed makes one */
    uint64 Scans = 0;

    /** The prefab library's reloads; an asset or entity file that changes, here or in another program, makes one */
    uint64 Reloads = 0;

    /** Changes when a tab opens, closes or comes in front; an open prefab is read as it is in its tab */
    uint64 Tabs = 0;

    /** The history changes of each open prefab but the one shown, saved or not */
    TArray<uint64> PrefabChanges;

    [[nodiscard]] bool operator==(const FPrefabScenesKey& Other) const = default;
};

// What the Instances panel's view was made from; the view is made again when any of it changes
struct FPrefabInstancesKey final
{
    /** What the other scenes depend on, and the prefab's own values too */
    FPrefabScenesKey Scenes;

    /** The instance that shows its overrides */
    FEntityId Expanded;

    /** The history changes of the open scene, which holds the listed instances */
    uint64 SceneChanges = 0;

    [[nodiscard]] bool operator==(const FPrefabInstancesKey& Other) const = default;
};

// What the Instances panel keeps between frames
struct FPrefabInstancesData final
{
    /** The view */
    FPrefabInstancesView View;

    /** What the view was made from; unset before the first */
    TOptional<FPrefabInstancesKey> ViewKey;

    /** The instance root that shows its overrides; none for none */
    FEntityId Expanded;

    /** What the other scenes were last looked up for, since reading scene files is slow */
    TOptional<FPrefabScenesKey> ScenesKey;

    /** The other scenes that hold instances of ScenesOf, each with how many, such as "Scenes/Arena" */
    TArray<FPrefabSceneCount> OtherScenes;
};
