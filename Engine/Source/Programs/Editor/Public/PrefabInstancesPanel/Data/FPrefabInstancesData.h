#pragma once

#include "CoreMinimal.h"
#include "Assets/FAssetId.h"
#include "PrefabInstancesPanel/PrefabInstancesPanelTypes.h"
#include "World/FEntityId.h"

// What the Instances panel keeps between frames
struct FPrefabInstancesData final
{
    /** The instance root that shows its overrides; none for none */
    FEntityId Expanded{};

    /** The prefab whose other scenes were last looked up */
    FAssetId ScenesOf{};

    /** The frame the other scenes were last looked up, as reading scene files is slow */
    uint64 ScenesFrame = 0;

    /** The other scenes that hold instances of ScenesOf, each with how many, such as "Scenes/Arena" */
    TArray<FPrefabSceneCount> OtherScenes{};
};
