#pragma once

#include "CoreMinimal.h"

// A scene that is not open, with how many instances of the prefab it holds
struct FPrefabSceneCount final
{
    /** The scene, such as "Scenes/Arena" */
    FString Scene{};

    /** How many instances it holds */
    int32 Count = 0;
};

// One value that an instance holds differently from its prefab, as the panel shows it
struct FPrefabOverrideView final
{
    /** The entity and the property, such as "Crystal › Sprite.Tint", or only the property on the root */
    FString Label{};

    /** The prefab's value, as text, or "none" when the prefab's entity lacks the component */
    FString PrefabValue{};

    /** The instance's value, as text */
    FString InstanceValue{};
};

// One instance of the prefab, as the panel shows it
struct FPrefabInstanceView final
{
    /** The instance's name */
    FString Name{};

    /** The scene that holds it, such as "Scenes/Moon" */
    FString Scene{};

    /** How many values it overrides, as text, such as "2 overrides"; "—" for a scene that is not open */
    FString Overrides{};

    /** True when it overrides at least one value */
    bool bOverridden = false;

    /** What it does, such as "follows the prefab" */
    FString Status{};

    /** True when it is in the open scene, so it can open to show its overrides */
    bool bInOpenScene = false;

    /** True when it shows its overrides */
    bool bExpanded = false;

    /** Its overrides, when expanded */
    TArray<FPrefabOverrideView> Rows{};
};

// The Instances panel: the prefab it shows, and its instances
struct FPrefabInstancesView final
{
    /** The prefab, such as "Prefabs/Ship"; empty when there is no prefab to show */
    FString Prefab{};

    /** The line under the title, such as "3 in 2 scenes · overrides are kept per instance" */
    FString Summary{};

    /** The instances: the open scene's first, then the other scenes' */
    TArray<FPrefabInstanceView> Instances{};

    /** What to do when there is no prefab to show */
    FString Empty{};
};
