#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "PrefabInstancesPanel/PrefabInstancesPanelTypes.h"
#include "World/FEntityId.h"

// What the Instances panel's view was made from; the view is made again when any of it changes
struct FPrefabInstancesKey final
{
    /** The prefab shown */
    FAssetId Prefab{};

    /** The open scene */
    FString Scene{};

    /** The instance that shows its overrides */
    FEntityId Expanded{};

    /** The editor's command runs */
    uint64 Runs = 0;

    /** The active tab's history changes */
    uint64 Changes = 0;

    /** The prefab library's reloads */
    uint64 Reloads = 0;

    [[nodiscard]] bool operator==(const FPrefabInstancesKey& Other) const = default;
};

// What the Instances panel keeps between frames
struct FPrefabInstancesData final
{
    /** The view */
    FPrefabInstancesView View{};

    /** What the view was made from; unset before the first */
    TOptional<FPrefabInstancesKey> ViewKey{};

    /** The instance root that shows its overrides; none for none */
    FEntityId Expanded{};

    /** What the other scenes were last looked up for: the prefab, the command runs and the reloads, as reading scene files is slow */
    TOptional<FPrefabInstancesKey> ScenesKey{};

    /** The other scenes that hold instances of ScenesOf, each with how many, such as "Scenes/Arena" */
    TArray<FPrefabSceneCount> OtherScenes{};
};
